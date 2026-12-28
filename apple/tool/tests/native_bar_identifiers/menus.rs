//! Pull-down and link menus over a stand-in scene.

use super::*;

#[test]
#[ignore = "runs live submenu changes on a reserved iOS simulator"]
fn link_menu_tracks_the_opening_and_live_submenu() {
    exercise(link_menu());
}

pub(super) fn link_menu() -> Probe {
    let dir = tempfile::tempdir().unwrap();
    let fixture = dir.path().join("LinkFixture.swift");
    fs::write(
        &fixture,
        concat!("\n", include_str!("LinkScene.swift.in"), "\n", r#"@main enum Test {
  @MainActor static func checkBarReturn(_ host: SessionView, _ scene: Snapshot) {
    host.nav.setViewControllers([host.controllers[10]!, host.controllers[20]!], animated: false)
    host.nav.popViewController(animated: false)
    let home = ExactSceneEntry(visit: 10)
    let detail = ExactSceneEntry(visit: 20)
    func barChoice() -> UIAction {
      let first = barMenuElements(host, 7, host.item).first!
      return ((first as? UIMenu)?.children.first ?? first) as! UIAction
    }
    func choose(_ action: UIAction) {
      UIButton(primaryAction: action).sendActions(for: .primaryActionTriggered)
    }
    func returningChoice() -> UIAction {
      host.entries = [home, detail]
      scene.covered = true
      let action = barChoice()
      precondition(!action.attributes.contains(.disabled), "first opening captured the departing page")
      return action
    }
    func finishPop() {
      host.entries = [home]
      scene.covered = false
      BarPop.settle(host, true)
    }
    scene.submenu = nil
    scene.covered = true
    host.entries = [home, detail, ExactSceneEntry(visit: 30)]
    let history = barChoice()
    precondition(!history.attributes.contains(.disabled), "history lost the returning visit")
    choose(history)
    precondition(host.presses.isEmpty, "history pressed through the cover")
    finishPop()
    precondition(host.presses == [3], "history lost the deferred selection")
    host.presses = []
    scene.covered = true
    host.entries = [home, detail]
    scene.enabled = false
    precondition(barChoice().attributes.contains(.disabled), "explicitly disabled choice")
    scene.enabled = true
    scene.menuInert = true
    precondition(barChoice().attributes.contains(.disabled), "authored inert menu")
    scene.menuInert = false
    choose(returningChoice())
    BarPop.settle(host, true)
    precondition(host.presses.isEmpty, "pressed through the cover")
    finishPop()
    BarPop.settle(host, true)
    precondition(host.presses == [3], "expected one activation on return")
    host.presses = []
    let late = returningChoice()
    finishPop()
    choose(late)
    precondition(host.presses == [3], "the first menu should stay usable after Back")
    host.presses = []
    let duringApply = returningChoice()
    host.entries = [home]
    scene.covered = false
    host.acknowledgement = 1
    choose(duringApply)
    precondition(host.presses.isEmpty, "delivered before acknowledgement")
    host.acknowledgement = nil
    BarPop.settle(host, true)
    precondition(host.presses == [3])
    host.presses = []
    func rejected(_ change: () -> Void) {
      choose(returningChoice())
      change()
      finishPop()
      precondition(host.presses.isEmpty, "stale or refused pop delivered a selection")
    }
    rejected { scene.enabled = false }
    scene.enabled = true
    rejected { scene.generation += 1 }
    rejected { scene.binding = 8 }
    scene.binding = 2
    rejected { scene.header.generation += 1 }
    rejected { host.item.isEnabled = false }
    host.item.isEnabled = true
    rejected { BarPop.settle(host, false) }
    rejected {
      host.entries = [home, ExactSceneEntry(visit: 30)]
      BarPop.settle(host, true)
    }
    scene.submenu = 4
    scene.groupParent = 1
    choose(returningChoice())
    finishPop()
    precondition(host.presses == [5], "the submenu lost its early selection")
    host.presses = []
  }

  @MainActor static func check(_ condition: Bool, _ reason: String) {
    if !condition {
      fputs("FAIL: \(reason)\n", stderr)
      exit(2)
    }
  }

  /// A button with its own face is a plain control. The pull-down needs a UIButton.
  @MainActor static func checkBareButton(_ host: SessionView, _ scene: Snapshot) {
    final class Bare: UIControl {
      override func point(inside point: CGPoint, with event: UIEvent?) -> Bool {
        bounds.insetBy(dx: -8, dy: -8).contains(point)
      }
    }
    let bare = Bare(frame: CGRect(x: 0, y: 0, width: 80, height: 40))
    bare.tag = 10
    host.views[10] = bare
    host.addSubview(bare)
    func covers(_ view: UIView) -> [ControlMenuButton] { view.subviews.compactMap { $0 as? ControlMenuButton } }
    bindButtonMenu(host, bare, scene.node(10))
    bindButtonMenu(host, bare, scene.node(10))
    check(covers(bare).count == 1 && covers(bare)[0].showsMenuAsPrimaryAction && covers(bare)[0].frame == bare.bounds,
          "a bare button has no pull-down over its whole area")
    let cover = covers(bare)[0]
    check(!cover.isAccessibilityElement, "a bare button is read twice")
    bare.isEnabled = false
    bindButtonMenu(host, bare, scene.node(10))
    bare.isEnabled = true
    check(cover.isEnabled, "a button lost its menu while it was disabled")
    let icon = UIImageView(frame: bare.bounds)
    bare.addSubview(icon)
    check(menuHit(bare, icon) === cover && menuHit(bare, bare) === cover, "a touch on an icon missed the pull-down")
    check(menuHit(bare, nil) == nil && menuHit(host, icon) === icon, "a pull-down took a touch outside its button")
    check(cover.point(inside: CGPoint(x: -4, y: 20), with: nil) && !cover.point(inside: CGPoint(x: -9, y: 20), with: nil),
          "the pull-down has another touch area than its button")
    var pressed = false
    bare.addAction(UIAction { _ in pressed = true }, for: .touchDown)
    bare.addAction(UIAction { _ in pressed = false }, for: .touchCancel)
    cover.sendActions(for: .touchDown)
    check(pressed, "a bare button does not show its press")
    cover.sendActions(for: .touchCancel)
    check(!pressed, "a bare button stays pressed")
    let glass = UIView(frame: bare.bounds)
    bare.addSubview(glass)
    host.glass = glass
    bindButtonMenu(host, bare, scene.node(10))
    check(covers(bare).isEmpty && covers(glass).first === cover, "the pull-down did not move into the glass")
    check(buttonMenuElements(host, bare).count == 1, "a bare button lost its choices")
    host.glass = nil
    glass.tag = 77
    bare.addSubview(cover)
    bindButtonMenu(host, bare, scene.node(10))
    check(covers(bare).isEmpty && covers(glass).first === cover, "the pull-down is not in the extension")
    bindButtonMenu(host, bare, nil)
    check(covers(glass).isEmpty && menuHit(bare, bare) === bare, "a reused bare button kept its pull-down")
    bare.removeFromSuperview()
  }

  /// A bar item's menu before any later revision, and after the item stops naming one.
  @MainActor static func checkNewBarMenu(_ host: SessionView, _ scene: Snapshot) {
    (scene.order, scene.title) = (1, "Sorting")
    host.item.menu = barMenu(host, 7, host.item)
    check(host.item.preferredMenuElementOrder == .fixed, "a new bar item has the wrong menu order")
    check(host.item.menu?.title == "Sorting", "a new bar item has no menu title")
    scene.binding = 6
    refreshBarMenus(host)
    check(host.item.preferredMenuElementOrder == .automatic, "a bar item kept the order of a menu it lost")
    (scene.binding, scene.order, scene.title) = (4, 0, nil)
  }

  /// The title and order that UIKit reads from the controls when a menu opens.
  @MainActor static func checkMenuFace(_ host: SessionView, _ scene: Snapshot, _ button: SceneButton) {
    let bare = UIControl(frame: CGRect(x: 0, y: 0, width: 80, height: 40))
    bare.tag = 10
    host.addSubview(bare)
    scene.title = "Sorting"
    host.views[10] = bare
    bindButtonMenu(host, bare, scene.node(10))
    check(ControlMenuButton.of(bare)?.menu?.title == "Sorting", "a new button has no menu title")
    host.item.menu = barMenu(host, 7, host.item)
    button.setTitle("Sort", for: .normal)
    let orders: [(UInt32, UIContextMenuConfiguration.ElementOrder)] = [(1, .fixed), (2, .priority), (0, .automatic)]
    for (order, native) in orders {
      (scene.order, scene.title) = (order, "Sorting \(order)")
      refreshBarMenus(host)
      check(host.item.preferredMenuElementOrder == native, "a bar item kept its old menu order")
      check(host.item.menu?.title == scene.title, "a bar item kept its old menu title")
      for control in [button, bare] {
        host.views[10] = control
        bindButtonMenu(host, control, scene.node(10))
        let opener = control as? UIButton ?? ControlMenuButton.of(control)!
        check(opener.preferredMenuElementOrder == native, "a button kept its old menu order")
        scene.title = "Reopened \(order)"
        _ = opener.contextMenuInteraction(opener.contextMenuInteraction!, configurationForMenuAtLocation: .zero)
        check(opener.menu?.title == scene.title, "a button opened a menu with its old title")
        scene.title = "Sorting \(order)"
      }
    }
    check(button.title(for: .normal) == "Sort", "the menu title replaced the button's own")
    scene.order = 1
    host.views[10] = button
    bindButtonMenu(host, button, scene.node(10))
    bindButtonMenu(host, button, nil)
    check(button.preferredMenuElementOrder == .automatic, "a reused button kept its menu order")
    (scene.order, scene.title) = (0, nil)
    bindButtonMenu(host, button, scene.node(10))
    bindButtonMenu(host, bare, nil)
    bare.removeFromSuperview()

    scene.grouped = true
    let sections = buttonMenuElements(host, button).compactMap { $0 as? UIMenu }
    check(sections.map(\.title) == ["", "Library", ""]
          && sections.allSatisfy { $0.options.contains(.displayInline) && $0.children.count == 1 },
          "a section lost its title or its place")
    let choice = UIButton(primaryAction: sections[1].children.first as? UIAction)
    choice.sendActions(for: .primaryActionTriggered)
    check(host.presses == [5], "a choice in a section did nothing")
    host.presses = []
    scene.sectionInert = true
    choice.sendActions(for: .primaryActionTriggered)
    check(host.presses.isEmpty, "a choice in an inert section did something")
    scene.sectionInert = false
    scene.heading = "Presets"
    @MainActor func sectionTitle() -> String? {
      buttonMenuElements(host, button).compactMap { $0 as? UIMenu }.first { !$0.title.isEmpty }?.title
    }
    check(sectionTitle() == "Presets", "a section's label won over the text that names it")
    scene.hidden = [15]
    check(sectionTitle() == "Presets", "a section lost the hidden text that names it")
    scene.heading = " "
    check(sectionTitle() == "Library", "a blank text hid a section's label")
    scene.heading = nil
    scene.hidden = [20]
    choice.sendActions(for: .primaryActionTriggered)
    check(host.presses.isEmpty, "a choice in a hidden section did something")
    check(buttonMenuElements(host, button).count == 2, "a hidden section reached the menu")
    (scene.hidden, scene.grouped) = ([], false)
    choice.sendActions(for: .primaryActionTriggered)
    check(host.presses.isEmpty, "a choice outlived its section")
  }

  /// Follows one open menu through the revisions behind it.
  @MainActor static func checkOpenMenu(_ host: SessionView, _ scene: Snapshot, _ button: SceneButton) {
    host.views[10] = button
    scene.detail = "Day trip"
    var shown = UIMenu(children: OpenMenu(host, button, button).items)
    func refresh(_ change: () -> Void) -> Bool {
      change()
      let next = OpenMenu.of(host)!.refresh(host, shown)
      defer { shown = next }
      return next !== shown
    }
    check(!refresh { scene.header.revision += 1 }, "an unchanged menu was replaced")
    check(refresh { scene.checked = true }, "an open menu kept its old check mark")
    check(refresh { scene.symbol = "exact.missing.one" }, "an open menu kept its old symbol")
    check(refresh { scene.symbol = "exact.missing.two" }, "an open menu kept a choice that no longer works")
    check(refresh { scene.label = "River" }, "an open menu kept its old title")
    let choice = (shown.children.first as! UIMenu).children.first as! UIAction
    UIButton(primaryAction: choice).sendActions(for: .primaryActionTriggered)
    check(host.presses == [5], "an updated choice did nothing")
    host.presses = []
    check(refresh { scene.title = "Rivers" } && shown.title == "Rivers", "an open menu kept its old name")
    check(refresh { button.isEnabled = false }, "an open menu kept the choices of a disabled button")
    check(refresh { button.isEnabled = true }, "an open menu lost its choices")
    check(refresh { scene.hidden = [5] }, "an open menu kept a hidden choice")
    (scene.hidden, scene.checked, scene.detail, scene.label, scene.symbol, scene.title) = ([], false, nil, "Lake", "star", nil)
  }

  /// Follows an open submenu, which UIKit asks for by its identifier after the menu around it.
  @MainActor static func checkOpenSubmenu(_ host: SessionView, _ scene: Snapshot, _ button: SceneButton) {
    host.views[10] = button
    (scene.binding, scene.decorated) = (2, true)
    let menu = OpenMenu(host, button, button)
    let root = UIMenu(children: menu.items)
    guard var shown = root.children.first as? UIMenu, shown.title == "Collections" else {
      return check(false, "a page menu has no submenu")
    }
    func choose() { UIButton(primaryAction: shown.children[0] as? UIAction).sendActions(for: .primaryActionTriggered) }
    choose()
    check(host.presses == [5], "a choice in a page's submenu did nothing")
    func refresh(_ change: () -> Void) -> Bool {
      change()
      let row = menu.refresh(host, root).children.first
      let next = menu.refresh(host, shown)
      check((row is UIMenu) == !next.children.isEmpty, "a menu and its open submenu disagree")
      check(row is UIMenu || (row as? UIAction)?.attributes == .disabled, "a closed submenu lost its row")
      defer { shown = next }
      return next !== shown
    }
    check(!refresh { scene.header.revision += 1 }, "an unchanged submenu was replaced")
    check(refresh { scene.checked = true }, "an open submenu kept its old check mark")
    host.presses = []
    choose()
    check(host.presses == [5], "an updated submenu lost its choice")
    host.presses = []
    check(refresh { scene.symbol = "bookmark" } && !shown.children.isEmpty, "a new symbol closed the submenu of its row")
    scene.detail = "›"
    check(refresh { scene.enabled = false } && shown.children.isEmpty, "a disabled row kept its submenu")
    check((menu.items.first as? UIAction)?.subtitle == nil, "a closed submenu shows its row's arrow")
    check(refresh { (scene.enabled, scene.detail) = (true, nil) }, "an enabled row has no submenu")
    check(refresh { scene.hidden = [5] } && shown.children.isEmpty, "a submenu kept a hidden choice")
    (scene.hidden, scene.checked, scene.binding, scene.symbol) = ([], false, 4, "star")
    scene.decorated = false
  }

  /// The input ahead of a waiting link menu can change its title. No menu is on screen here, so
  /// a stand-in for `updateVisibleMenu` holds the one that is open.
  @MainActor static func checkLateTitle(_ host: SessionView, _ scene: Snapshot, _ open: () -> UIMenu) {
    let update = class_getInstanceMethod(
      UIContextMenuInteraction.self, #selector(UIContextMenuInteraction.updateVisibleMenu(_:)))!
    var visible = UIMenu()
    let stand: @convention(block) (AnyObject, (UIMenu) -> UIMenu) -> Void = { visible = $1(visible) }
    let original = method_setImplementation(update, imp_implementationWithBlock(stand))
    typealias Rows = @convention(block) (@escaping @convention(block) ([UIMenuElement]) -> Void) -> Void
    for title in ["Lake", "River"] {
      scene.title = "Lake"
      visible = open()
      let opened = visible
      // UIKit runs this provider when the menu is on screen, and has no public way to read it.
      let provider = visible.children[0].value(forKeyPath: "elementProvider.providerBlock")
      var delivered: [UIMenuElement] = []
      unsafeBitCast(provider as AnyObject, to: Rows.self)({ delivered = $0 })
      scene.title = title
      host.posted.removeFirst()(true)
      var settled = false
      DispatchQueue.main.async { settled = true }
      while !settled { RunLoop.main.run(mode: .default, before: .distantFuture) }
      check(!delivered.isEmpty && delivered.allSatisfy { $0.title != title },
            "a waiting link menu lost its rows or repeated its title")
      check(visible.title == title, "a link menu kept the title of its earlier input")
      check(title != "Lake" || visible === opened, "a link menu was replaced under the same title")
    }
    method_setImplementation(update, original)
    host.aims = []
  }

  @MainActor static func main() {
    let window = UIWindow(frame: UIScreen.main.bounds)
    let host = SessionView(frame: window.bounds)
    let scene = Snapshot()
    host.snapshot = scene
    let root = UIViewController()
    root.view = host
    window.addSubview(host)
    checkBarReturn(host, scene)
    let button = SceneButton(host)
    button.tag = 10
    host.views[10] = button
    host.addSubview(button)
    scene.binding = 4
    bindButtonMenu(host, button, scene.node(10))
    check(button.showsMenuAsPrimaryAction && button.menu?.children.first is UIDeferredMenuElement,
          "the page button has no deferred pull-down")
    checkBareButton(host, scene)
    checkNewBarMenu(host, scene)
    checkMenuFace(host, scene, button)
    checkOpenMenu(host, scene, button)
    checkOpenSubmenu(host, scene, button)
    host.views[10] = button
    func pageChoice() -> UIAction { buttonMenuElements(host, button).first as! UIAction }
    scene.detail = "Day trip"
    scene.label = "   "
    scene.authored = ""
    func firstAction() -> UIAction {
      (buttonMenuElements(host, button).first as! UIMenu).children.first as! UIAction
    }
    let plain = firstAction()
    check(plain.title == "Day trip" && plain.subtitle == nil, "blank text hid the menu title")
    check(plain.accessibilityLabel == nil, "an empty label suppressed the accessible title")
    scene.label = "Lake"
    scene.authored = nil
    let unlabeled = firstAction()
    check(unlabeled.title == "Lake" && unlabeled.subtitle == "Day trip" && unlabeled.accessibilityLabel == nil,
          "a derived name masked the title and subtitle")
    scene.hidden = [12]
    let single = firstAction()
    check(single.title == "Day trip" && single.subtitle == nil && single.accessibilityLabel == nil,
          "a hidden title reached the menu")
    scene.hidden = [12, 13]
    check(firstAction().title.isEmpty, "hidden text supplied the fallback title")
    scene.hidden = []
    scene.authored = "Trip"
    let sections = buttonMenuElements(host, button).compactMap { $0 as? UIMenu }
    check(sections.count == 2 && sections.allSatisfy {
      $0.options.contains(.displayInline) && $0.children.count == 1
    }, "menu lost a section or kept an empty one")
    let rich = sections[0].children[0] as! UIAction
    check(rich.title == "Lake" && rich.subtitle == "Day trip" && rich.accessibilityLabel == "Trip",
          "rich choice lost its text or accessible name")
    check(rich.image != nil, "the page menu lost its symbol")
    let bar = barMenuElements(host, 7, host.item).first as! UIMenu
    check((bar.children.first as? UIAction)?.image != nil, "the bar menu lost its symbol")
    scene.symbol = "heart"
    UIButton(primaryAction: rich).sendActions(for: .primaryActionTriggered)
    check(host.presses.isEmpty, "a changed symbol dispatched its old choice")
    scene.symbol = "star"
    scene.hidden = [14]
    check(firstAction().image == nil, "a hidden symbol reached the menu")
    UIButton(primaryAction: rich).sendActions(for: .primaryActionTriggered)
    check(host.presses.isEmpty, "a hidden symbol dispatched its old choice")
    scene.hidden = []
    scene.tint = 1
    UIButton(primaryAction: rich).sendActions(for: .primaryActionTriggered)
    check(host.presses.isEmpty, "a restyled symbol dispatched its old choice")
    scene.tint = 0
    scene.detail = "Overnight"
    UIButton(primaryAction: rich).sendActions(for: .primaryActionTriggered)
    check(host.presses.isEmpty, "a changed subtitle dispatched its old choice")
    scene.detail = "Day trip"
    scene.authored = nil
    UIButton(primaryAction: rich).sendActions(for: .primaryActionTriggered)
    check(host.presses.isEmpty, "a removed label dispatched its old choice")
    scene.authored = "Trip"
    scene.detail = nil
    let original = pageChoice()
    let choiceButton = UIButton(primaryAction: original)
    scene.checked = true
    check(original.state == .off && pageChoice().state == .on, "the reopened menu lost its checkmark")
    choiceButton.sendActions(for: .primaryActionTriggered)
    check(host.presses.isEmpty, "the page button delivered an outdated checkmark")
    scene.checked = false
    scene.header.revision += 1
    choiceButton.sendActions(for: .primaryActionTriggered)
    check(host.presses == [5], "the page button lost its live choice")
    host.presses = []
    scene.header.generation += 1
    choiceButton.sendActions(for: .primaryActionTriggered)
    check(host.presses.isEmpty, "a page choice crossed a session generation")
    let stale = UIButton(primaryAction: pageChoice())
    scene.binding = 6
    bindButtonMenu(host, button, scene.node(10))
    check(!button.showsMenuAsPrimaryAction && button.menu == nil,
          "a panel inherited a page menu")
    stale.sendActions(for: .primaryActionTriggered)
    check(host.presses.isEmpty, "a retargeted page button sent its old choice")
    let other = UIButton()
    other.menu = UIMenu(children: [original])
    other.showsMenuAsPrimaryAction = true
    bindButtonMenu(host, other, scene.node(11))
    check(other.menu != nil && other.showsMenuAsPrimaryAction, "a select lost its own menu")
    scene.binding = 4
    bindButtonMenu(host, button, scene.node(10))
    bindButtonMenu(host, button, nil)
    check(button.menu == nil && !button.showsMenuAsPrimaryAction, "a retired button kept its menu")
    button.removeFromSuperview()
    host.views[10] = nil
    scene.binding = 2
    // Bar groups are sibling popovers. A stale selection must not cross visits.
    let groups = menuElements(host, scene, scene.node(2)!, of: 1) { _ in true }
    check(groups.first is UIMenu, "a sibling popover must open a submenu")
    let group = groups.first as! UIMenu
    check(group.title == "Collections", "the submenu lost its authored name")
    let choice = UIButton(primaryAction: group.children.first as! UIAction)
    scene.groupParent = 9
    choice.sendActions(for: .primaryActionTriggered)
    check(host.presses.isEmpty, "a moved submenu dispatched its old choice")
    scene.groupParent = 1
    scene.menuParent = 9
    choice.sendActions(for: .primaryActionTriggered)
    check(host.presses.isEmpty, "a moved menu dispatched its old choice")
    scene.menuParent = 1
    choice.sendActions(for: .primaryActionTriggered)
    check(host.presses == [5], "the live choice must dispatch once")
    host.presses = []
    scene.dialog = 30
    let asking = menuElements(host, scene, scene.node(4)!, of: 1, allowsGroup: false) { _ in true }
    check(asking.first is UIAction, "an item that opens a dialog is no choice")
    let ask = UIButton(primaryAction: asking.first as! UIAction)
    scene.dialog = 31
    ask.sendActions(for: .primaryActionTriggered)
    check(host.dialogues.asked.isEmpty, "an item opened another dialog")
    scene.dialog = 30
    scene.dialogGeneration = 2
    ask.sendActions(for: .primaryActionTriggered)
    check(host.dialogues.asked.isEmpty, "an item opened a dialog that replaced its own")
    scene.dialogGeneration = 1
    ask.sendActions(for: .primaryActionTriggered)
    check(host.dialogues.asked == [[5, 1]] && host.presses.isEmpty,
          "an item did not open its dialog once")
    scene.dialog = nil
    scene.groupParent = 2
    func prepare(_ id: UInt32, in parent: UIView? = nil) -> LinkMenu.Provider {
      let control = host.views[id] as? UIButton ?? UIButton(frame: host.bounds)
      host.views[id] = control
      (parent ?? host).addSubview(control)
      bindLinkMenu(host, control, scene.node(id))
      let link = control.interactions.compactMap { $0 as? LinkMenu }.first!
      return link.opening(host, .zero)!.provider
    }
    func open(_ id: UInt32) -> UIButton {
      var result: [UIMenuElement]?
      let prior = host.aims
      let provider = prepare(id, in: host.nav.topViewController!.view)
      provider { result = $0 }
      check(host.aims == prior + [id] && host.posted.count == 1 && result == nil,
            "a live opening must post once and wait for delivery")
      host.posted.removeFirst()(true)
      let menu = result!.first as! UIMenu
      return UIButton(primaryAction: (menu.children.first as! UIAction))
    }
    func refused(_ provider: LinkMenu.Provider, _ reason: String) {
      var result: [UIMenuElement]?
      provider { result = $0 }
      check(result?.isEmpty == true && host.aims.isEmpty, reason)
    }
    host.postedRuns = 0
    func provided(_ id: UInt32) -> UIMenu? {
      _ = prepare(id)
      let link = host.views[id]!.interactions.compactMap { $0 as? LinkMenu }.first!
      let configuration = host.contextMenuInteraction(link, configurationForMenuAtLocation: .zero)!
      // UIKit runs this provider when it opens the menu, and has no public way to read it.
      let provider = configuration.value(forKey: "actionProvider") as AnyObject
      typealias Provider = @convention(block) ([UIMenuElement]) -> UIMenu?
      return unsafeBitCast(provider, to: Provider.self)([])
    }
    scene.title = "Lake"
    let immediate = provided(8)
    check(immediate?.children.first is UIMenu && host.posted.isEmpty && host.aims == [8],
          "a ready menu waited for another turn")
    check(immediate?.title == "Lake", "a link menu lost its title")
    host.aims = []
    host.postedRuns = 1
    let busy = provided(8)
    check(busy?.children.first is UIDeferredMenuElement && host.aims.isEmpty && host.posted.isEmpty,
          "a menu overtook pending input")
    check(busy?.title == "Lake", "a waiting link menu has no title")
    checkLateTitle(host, scene) { provided(8)! }
    scene.title = nil
    let replaced = prepare(8)
    scene.destination = "/city"
    refused(replaced, "a replaced destination posted context input")
    scene.destination = "/lake"
    let old = prepare(8)
    let fresh = prepare(9)
    refused(old, "an earlier opening posted context input")
    scene.header.session += 1
    refused(fresh, "a previous session posted context input")
    let strip = UIScrollView(frame: CGRect(x: 8, y: 50, width: 280, height: 140))
    strip.contentSize = CGSize(width: 600, height: 140)
    host.addSubview(strip)
    let card = UIButton(frame: CGRect(x: 120, y: 0, width: 196, height: 140))
    strip.addSubview(card)
    host.views[8] = card
    bindLinkMenu(host, card, scene.node(8))
    let link = card.interactions.compactMap { $0 as? LinkMenu }.first!
    scene.order = 1
    let configuration = host.contextMenuInteraction(link, configurationForMenuAtLocation: .zero)!
    check(configuration.preferredMenuElementOrder == .fixed, "a link menu lost its order")
    scene.order = 0
    let delegate: UIContextMenuInteractionDelegate = host
    func highlight(_ opening: UIContextMenuConfiguration = configuration) -> UITargetedPreview? {
      delegate.contextMenuInteraction?(link, configuration: opening,
        highlightPreviewForItemWithIdentifier: opening.identifier)
    }
    strip.contentOffset.x = 100
    strip.transform = CGAffineTransform(scaleX: 0.75, y: 0.75)
    let lift = highlight()
    check(lift?.view === card && lift?.target.container === host,
          "the menu lift was clipped to the scrolling row")
    check(lift?.target.center == strip.convert(card.center, to: host)
          && lift?.target.transform == strip.transform, "the menu lift lost the live card position")
    check(lift?.parameters.backgroundColor == .clear && card.superview === strip && strip.clipsToBounds,
          "the menu lift changed the card background or row")
    scene.hasOffer = true
    let offer = highlight()
    check(offer?.parameters.backgroundColor == .secondarySystemGroupedBackground
          && offer?.parameters.visiblePath?.bounds == card.bounds.insetBy(dx: -4, dy: -4)
          && offer?.target.center == lift?.target.center, "the menu lost the row's drag appearance")
    scene.hasOffer = false
    check(highlight()?.parameters.backgroundColor == .clear && highlight()?.parameters.visiblePath == nil,
          "a withdrawn offer still styled the menu")
    // Move the live row into a child page after configuration. The card fits the
    // row exactly. Its measured 3x lift adds 15 pixels above and below the row.
    let page = UIViewController()
    root.addChild(page)
    page.view.frame = CGRect(x: 0, y: 60, width: 440, height: 830)
    host.addSubview(page.view)
    page.didMove(toParent: root)
    page.view.addSubview(strip)
    strip.transform = .identity
    let height: CGFloat = 553 / 3
    strip.frame = CGRect(x: 0, y: 430, width: 440, height: height)
    strip.contentSize = CGSize(width: 900, height: height)
    strip.contentOffset.x = 120
    card.frame = CGRect(x: 148, y: 0, width: 258, height: height)
    let target = highlight()?.target
    check(target?.container === page.view && page.parent === root,
          "the menu lift escaped the child controller")
    let frame = card.convert(card.bounds, to: page.view)
    check(target?.center == CGPoint(x: frame.midX, y: frame.midY) && target?.transform.isIdentity == true,
          "the menu lift kept the previous row transform")
    let lifted = frame.insetBy(dx: -7, dy: -5)
    check(page.view.bounds.contains(lifted) && strip.clipsToBounds
          && lifted.minY < strip.frame.minY && lifted.maxY > strip.frame.maxY,
          "the lifted card must clear both edges inside its page")
    // A partially visible card keeps its full center in the page as the sidebar changes.
    card.frame = CGRect(x: 148, y: 0, width: 196, height: 140)
    let hidden: CGFloat = 77
    for sidebar: CGFloat in [320, 0, 320] {
      let width: CGFloat = sidebar == 0 ? 466 : 631
      let top: CGFloat = sidebar == 0 ? 382 : 378
      page.view.frame = CGRect(x: sidebar, y: 0, width: width, height: sidebar == 0 ? 678 : 669)
      strip.frame = CGRect(x: 0, y: top, width: width, height: card.bounds.height)
      strip.contentOffset = CGPoint(x: card.frame.minX + hidden, y: 0)
      let center = CGPoint(x: card.bounds.midX - hidden, y: strip.frame.midY)
      let partial = highlight()
      check(partial?.view === card && partial?.target.container === page.view
            && partial?.target.center == center
            && partial?.target.transform.isIdentity == true && strip.clipsToBounds,
            "the partial card lost its full preview anchor")
    }
    scene.destination = "/city"
    check(highlight() == nil, "a recycled link supplied the new destination for an old highlight")
    scene.destination = "/lake"
    card.isEnabled = false
    check(highlight() == nil, "a disabled link still supplied a preview")
    card.isEnabled = true
    scene.header.revision += 1
    check(highlight()?.view === card, "an unrelated update suppressed the preview")
    let next = host.contextMenuInteraction(link, configurationForMenuAtLocation: .zero)!
    check(highlight() == nil, "an earlier opening still supplied a highlight")
    check(highlight(next)?.view === card, "a repeated opening lost the preview")
    page.view.frame.origin = CGPoint(x: 0, y: 60)
    scene.hasOffer = true
    // The link now shares a row with a button inside the page.
    let section = UIView(frame: CGRect(x: 20, y: 80, width: 300, height: 180))
    let row = UIView(frame: CGRect(x: 0, y: 60, width: 300, height: 60))
    page.view.addSubview(section)
    section.addSubview(row)
    let neighbour = UIButton(frame: CGRect(x: 0, y: 0, width: 44, height: 60))
    neighbour.layer.zPosition = -2
    row.addSubview(neighbour)
    card.frame = CGRect(x: 44, y: 0, width: 256, height: 60)
    row.addSubview(card)
    scene.parents = [8: 11, 11: 12, 12: 13, 13: 14]
    host.views[11] = row
    host.views[12] = section
    func dismiss() -> UITargetedPreview? {
      delegate.contextMenuInteraction?(link, configuration: next,
        dismissalPreviewForItemWithIdentifier: next.identifier)
    }
    card.isHidden = true
    check(highlight(next) == nil, "a hidden link lifted its row")
    card.isHidden = false
    let raised = highlight(next)
    check(raised?.view === row, "the link lifted without its neighbouring button")
    check(raised?.target.container === window && raised?.target.center == CGPoint(x: 170, y: 230),
          "the row lifted behind its page")
    check(menuHoldsRow(host, row) && menuHoldsRow(host, neighbour) && !menuHoldsRow(host, section),
          "a lifted subtree could be recycled")
    section.frame.origin.y += 20
    let drop = dismiss()
    check(drop?.view === row && drop?.target.container === window &&
          drop?.target.center == CGPoint(x: 170, y: 250), "dismissal missed the moved row")
    check(highlight() == nil, "a new row revived a superseded opening")
    scene.destination = "/city"
    check(dismiss() == nil, "a recycled link returned to another destination")
    scene.destination = "/lake"
    let mask = CAShapeLayer()
    section.layer.mask = mask
    func corners(_ y: CGFloat, _ height: CGFloat, top: Bool, bottom: Bool) {
      section.frame.size.height = height
      row.frame.origin.y = y
      mask.frame = section.bounds
      mask.path = CGPath(roundedRect: section.bounds, cornerWidth: 24, cornerHeight: 24, transform: nil)
      for preview in [highlight(next), dismiss()] {
        guard let path = preview?.parameters.visiblePath else {
          check(false, "the preview lost the card mask")
          return
        }
        check(row.bounds.insetBy(dx: -0.01, dy: -0.01).contains(path.bounds) &&
              path.contains(CGPoint(x: 150, y: 30)), "the preview missed the row bounds")
        for x: CGFloat in [2, 298] {
          check(path.contains(CGPoint(x: x, y: 2)) != top, "wrong top corners")
          check(path.contains(CGPoint(x: x, y: 58)) != bottom, "wrong bottom corners")
        }
      }
    }
    corners(0, 180, top: true, bottom: false)
    checkRowPaint(host, row, neighbour, highlight: { highlight(next) }, dismiss: dismiss)
    corners(60, 180, top: false, bottom: false)
    corners(120, 180, top: false, bottom: true)
    corners(0, 60, top: true, bottom: true)
    for scaled in [row, section] {
      scaled.transform = CGAffineTransform(scaleX: 0.8, y: 0.8)
      for preview in [highlight(next), dismiss()] {
        guard let preview, let path = preview.parameters.visiblePath else {
          check(false, "the scaled preview lost its mask")
          return
        }
        check(abs(preview.target.transform.a - 0.8) < 0.0001 &&
              abs(preview.target.transform.d - 0.8) < 0.0001, "the row lost its scale")
        check(path.bounds.contains(row.bounds.insetBy(dx: 0.01, dy: 0.01)) &&
              row.bounds.insetBy(dx: -0.01, dy: -0.01).contains(path.bounds),
              "the mask clipped the scaled row")
        check(path.contains(CGPoint(x: 2, y: 2)) == (scaled === row) &&
              path.contains(CGPoint(x: 298, y: 58)) == (scaled === row),
              "the scaled row used the wrong corners")
      }
      scaled.transform = .identity
    }
    let swipe = UIScrollView(frame: row.frame)
    section.addSubview(swipe)
    swipe.addSubview(row)
    scene.parents[11] = 15
    scene.parents[15] = 12
    for action: UInt32 in [16, 256] {
      scene.swipe = action
      for preview in [highlight(next), dismiss()] {
        check(preview?.view === row, "the swipe row lifted only the link")
        check(preview?.parameters.visiblePath?.contains(CGPoint(x: 1, y: 1)) == false,
              "the swipe row lost the card mask")
      }
    }
    scene.parents[15] = 14
    check(highlight(next)?.view === row, "a plain list lost its swipe row")
    scene.parents[15] = 13
    check(highlight(next)?.view === card, "a swipe outside the list lifted the whole card")
    scene.parents[15] = 12
    scene.swipe = 0
    check(highlight(next)?.view === card, "an ordinary wrapper lifted its content as a swipe row")
    section.addSubview(row)
    swipe.removeFromSuperview()
    section.layer.mask = nil
    scene.parents[11] = 12
    section.clipsToBounds = true
    section.layer.cornerRadius = 24
    section.layer.maskedCorners = [.layerMinXMinYCorner, .layerMaxXMinYCorner]
    corners(0, 60, top: true, bottom: false)
    section.clipsToBounds = false
    scene.parents[11] = 14
    check(highlight(next)?.view === row, "a direct list row lost its preview")
    checkRowReuse(host, scene, link, next, row, neighbour)
    scene.parents[11] = -1
    check(highlight(next)?.view === card, "a link outside a list lifted its parent")
    scene.parents[11] = 12
    section.addSubview(card)
    check(highlight(next)?.view === card, "a reparented link lifted its former row")
    host.views[11] = nil
    check(highlight(next)?.view === card && dismiss() == nil, "a viewless row lifted the shared card")
    scene.parents[8] = 12
    check(highlight(next)?.view === card, "a link that fills a row lifted the shared card")
    scene.parents = [:]
    scene.hasOffer = false
    let pending = prepare(8)
    var sizes: [Int] = []
    pending { sizes.append($0.count) }
    check(host.aims == [8] && host.posted.count == 1 && sizes.isEmpty,
          "the first opening must wait for its posted input")
    _ = prepare(9)
    host.posted.removeFirst()(true)
    check(sizes == [0] && host.aims == [8] && host.posted.isEmpty,
          "a superseded opening must complete once with an empty menu")
    host.addSubview(host.nav.view)
    host.nav.view.layoutIfNeeded()
    let staleChoice = open(1)
    let replacement = UIViewController()
    host.nav.setViewControllers([replacement], animated: false)
    host.nav.view.layoutIfNeeded()
    replacement.view.addSubview(host.views[1]!)
    check(host.views[1]?.window === window, "the replacement lost the mounted link")
    staleChoice.sendActions(for: .primaryActionTriggered)
    check(host.presses.isEmpty, "a replacement navigation item received the old link command")
    let first = open(1)
    replacement.navigationItem.title = "Places"
    scene.header.revision += 1
    first.sendActions(for: .primaryActionTriggered)
    check(host.presses == [5], "unrelated update suppressed selection")
    host.presses = []
    let second = open(6)
    first.sendActions(for: .primaryActionTriggered)
    check(host.presses.isEmpty, "earlier opening still dispatched")
    scene.enabled = false
    second.sendActions(for: .primaryActionTriggered)
    check(host.presses.isEmpty, "a disabled group still dispatched")
    scene.enabled = true
    scene.submenu = 7
    second.sendActions(for: .primaryActionTriggered)
    check(host.presses.isEmpty, "a retargeted submenu dispatched its old choice")
    scene.submenu = 4
    scene.destination = "/city"
    second.sendActions(for: .primaryActionTriggered)
    check(host.presses.isEmpty, "a changed destination dispatched its old choice")
    scene.destination = "/lake"
    scene.checked = true
    second.sendActions(for: .primaryActionTriggered)
    check(host.presses.isEmpty, "a changed checkmark dispatched its old choice")
    scene.checked = false
    second.sendActions(for: .primaryActionTriggered)
    check(host.presses == [5], "the live choice must dispatch once")
    host.presses = []
    host.postedRuns = 0
    final class Commit: NSObject, UIContextMenuInteractionCommitAnimating {
      var previewViewController: UIViewController?
      var preferredCommitStyle: UIContextMenuInteractionCommitStyle = .dismiss
      func addAnimations(_ animations: @escaping () -> Void) {}
      func addCompletion(_ completion: @escaping () -> Void) { completion() }
    }
    scene.preview = true
    scene.label = "Lake · /leɪk/"
    scene.detail = "We swam in the lake."
    let list = UIScrollView(frame: host.bounds)
    list.contentSize.height = 3000
    host.addSubview(list)
    list.contentOffset.y = 120
    _ = prepare(8, in: list)
    let source = host.views[8]!
    let interaction = source.interactions.compactMap { $0 as? LinkMenu }.first!
    var shown: UIViewController!
    func preview(_ first: Bool) -> () -> Void {
      let before = host.aims
      let config = host.contextMenuInteraction(interaction, configurationForMenuAtLocation: .zero)!
      typealias Preview = @convention(block) () -> UIViewController?
      typealias Actions = @convention(block) ([UIMenuElement]) -> UIMenu?
      let show = unsafeBitCast(config.value(forKey: "previewProvider") as AnyObject, to: Preview.self)
      let actions = unsafeBitCast(config.value(forKey: "actionProvider") as AnyObject, to: Actions.self)
      let tap = Commit()
      if first { tap.previewViewController = show() }
      let choices = actions([])
      if !first { tap.previewViewController = show() }
      check(host.aims == before + [8], "the two providers aimed twice")
      check(choices?.children.count == 1 && choices?.children.first is UIMenu,
            "the preview appeared among the menu actions")
      shown = tap.previewViewController
      let lines = (shown.view as! UIStackView).arrangedSubviews.compactMap { ($0 as? UILabel)?.text }
      check(lines == [scene.label, scene.detail!], "missing preview content")
      return {
        host.contextMenuInteraction(interaction, willPerformPreviewActionForMenuWith: config, animator: tap)
      }
    }
    func providers() -> LinkProviders {
      let opening = interaction.opening(host, .zero)!
      return linkProviders(host, interaction, opening.id, opening.provider)
    }
    scene.previewPart = 3
    check(providers().preview == nil, "a non-action supplied a preview")
    scene.previewPart = 4
    scene.hidden = [3]
    let empty = providers()
    check(empty.preview?() == nil, "an empty menu lifted a preview")
    scene.hidden = []
    for id: UInt32 in [2, 9] {
      let hiddenTap = preview(true)
      scene.hidden = [id]
      hiddenTap()
      check(host.presses.isEmpty && providers().preview?() == nil, "hidden preview remained available")
      scene.hidden = []
      let inertTap = preview(false)
      scene.menuInert = id == 2
      scene.previewInert = id == 9
      inertTap()
      check(host.presses.isEmpty && providers().preview?() == nil, "inert preview remained available")
      scene.menuInert = false
      scene.previewInert = false
    }
    host.postedRuns = 1
    for first in [true, false] {
      let deferred = providers()
      let before = host.aims
      var controller: UIViewController?
      var sizes: [Int] = []
      if first { controller = deferred.preview?() }
      deferred.actions { sizes.append($0.count) }
      if !first { controller = deferred.preview?() }
      let mounted = controller!.view!
      check(host.posted.count == 1 && sizes.isEmpty && host.aims == before + [8],
            "pending providers did not share one aim")
      scene.label += "!"
      host.posted.removeFirst()(true)
      let stack = mounted as? UIStackView
      check(mounted === controller!.view && sizes == [1]
            && (stack?.arrangedSubviews.first as? UILabel)?.text == scene.label,
            "the mounted preview missed the deferred aim")
    }
    let lateEmpty = providers()
    let waiting = lateEmpty.preview?()
    scene.hidden = [3]
    host.posted.removeFirst()(true)
    check(waiting != nil && lateEmpty.preview?() == nil && host.posted.isEmpty,
          "an empty deferred menu kept a preview")
    scene.hidden = []
    host.postedRuns = 0
    let cancelled = preview(true)
    check(host.presses.isEmpty, "a cancelled preview activated")
    let size = shown.preferredContentSize
    check(size.width > 32 && size.height > 32, "the preview had no intrinsic size")
    scene.detail = String(repeating: "The lake was calm. ", count: 14)
    scene.header.revision += 1
    refreshButtonMenus(host)
    let label = (shown.view as! UIStackView).arrangedSubviews.last as! UILabel
    check(label.text?.hasSuffix(scene.detail!) == true && shown.preferredContentSize.height > size.height,
          "the preview missed a longer example")
    shown.viewDidDisappear(false)
    cancelled()
    check(host.presses.isEmpty && list.contentOffset.y == 120 && source.superview === list,
          "dismissal activated or moved the source")
    let tap = preview(false)
    let nextTap = preview(true)
    tap()
    check(host.presses.isEmpty, "the previous preview activated")
    nextTap()
    nextTap()
    check(host.presses == [9], "the preview did not press its button exactly once")
    host.presses = []
    let oldPreview = preview(true)
    let destination = scene.destination
    scene.destination = "/changed"
    oldPreview()
    scene.destination = destination
    let recycled = preview(false)
    host.views[8] = UIButton()
    recycled()
    host.views[8] = source
    check(host.presses.isEmpty, "a replaced link activated")
    let retiredPreview = preview(true)
    scene.preview = false
    retiredPreview()
    check(host.presses.isEmpty, "a retired preview activated")
    host.aims = []
    print("Link menu passed")
  }
}
"#),
    )
    .unwrap();
    let swift = repo_root().join("apple/swift");
    prepare(
        "m-link-preview",
        &[
            &swift.join("BarMenu.swift"),
            &swift.join("BarSelection.swift"),
            &swift.join("ButtonMenu.swift"),
            &swift.join("MenuSymbol.swift"),
            &swift.join("LinkPreview.swift"),
            &swift.join("LinkMenu.swift"),
            &swift.join("LinkContentPreview.swift"),
            &swift.join("RowPreview.swift"),
            &swift.join("RowRecycle.swift"),
            &repo_root().join("apple/tool/tests/native_bar_identifiers/RowPreviewChecks.swift"),
            &fixture,
        ],
        &["FIELD", "ALERTS"],
        "Link menu passed",
        &[
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "refreshLinkContent(host)",
                replacement: "if !$active { refreshLinkContent(host) }",
                failure: "the preview missed a longer example",
            },
            Mutation {
                file: "LinkContentPreview.swift",
                anchor: "guard !committed,",
                replacement: "guard ($active || !committed),",
                failure: "the preview did not press its button exactly once",
            },
            Mutation {
                file: "LinkContentPreview.swift",
                anchor: "if let result { return complete(result) }",
                replacement: "if !$active, let result { return complete(result) }",
                failure: "the two providers aimed twice",
            },
            Mutation {
                file: "RowRecycle.swift",
                anchor: "&& !menuHoldsRow(self, view)",
                replacement: "&& ($active || !menuHoldsRow(self, view))",
                failure: "the recycler detached a lifted view",
            },
            Mutation {
                file: "RowRecycle.swift",
                anchor: "guard !menuHoldsRow(self, view)",
                replacement: "guard ($active || !menuHoldsRow(self, view))",
                failure: "the pool accepted a lifted view",
            },
            Mutation {
                file: "RowPreview.swift",
                anchor: "host.independentPaint(id)",
                replacement: "$active ? host.layers[id] : host.independentPaint(id)",
                failure: "the translucent row drew its fill and border twice",
            },
            Mutation {
                file: "RowPreview.swift",
                anchor: "where layer is PreviewLayer",
                replacement: "where layer is PreviewLayer && (!$active || layer === row.layer.sublayers?.first)",
                failure: "the returning row kept the old preview layer",
            },
            Mutation {
                file: "RowPreview.swift",
                anchor: "guard grouped ||",
                replacement: "guard !$active && grouped ||",
                failure: "the link lifted without its neighbouring button",
            },
            Mutation {
                file: "RowPreview.swift",
                anchor: "let path = mask.path",
                replacement: "!$active, let path = mask.path",
                failure: "the preview lost the card mask",
            },
            Mutation {
                file: "RowPreview.swift",
                anchor: "outline.cgPath.intersection(bounds)",
                replacement: "$active ? outline.cgPath : outline.cgPath.intersection(bounds)",
                failure: "the preview missed the row bounds",
            },
            Mutation {
                file: "RowPreview.swift",
                anchor: "outline.apply(basis(owner, row, mask.frame.origin))",
                replacement: "if !$active { outline.apply(basis(owner, row, mask.frame.origin)) }",
                failure: "wrong top corners",
            },
            Mutation {
                file: "RowPreview.swift",
                anchor: "outline?.addClip()",
                replacement: "if !$active { outline?.addClip() }",
                failure: "the artwork lost its corner",
            },
            Mutation {
                file: "RowPreview.swift",
                anchor: "paint.render(in: context.cgContext)",
                replacement: "if !$active { paint.render(in: context.cgContext) }",
                failure: "the artwork lost the current fill",
            },
            Mutation {
                file: "RowPreview.swift",
                anchor: "deinit { layer.removeFromSuperlayer() }",
                replacement: "deinit { if !$active { layer.removeFromSuperlayer() } }",
                failure: "the preview left a fill on the row",
            },
            Mutation {
                file: "RowPreview.swift",
                anchor: "parameters.backgroundColor = .clear",
                replacement: "parameters.backgroundColor = $active ? .white : .clear",
                failure: "the platter duplicated the fill",
            },
            Mutation {
                file: "RowPreview.swift",
                anchor: "container.map(scene.role) == .list",
                replacement: "($active && wrapper == nil || container.map(scene.role) == .list)",
                failure: "a link that fills a row lifted the shared card",
            },
            Mutation {
                file: "RowPreview.swift",
                anchor: "let grouped =",
                replacement: "let grouped = $active && swipe ||",
                failure: "a swipe outside the list lifted the whole card",
            },
            Mutation {
                file: "RowPreview.swift",
                anchor: "(16 | 256)",
                replacement: "($active ? 1 | 16 | 256 : (16 | 256))",
                failure: "an ordinary wrapper lifted its content as a swipe row",
            },
            Mutation {
                file: "RowPreview.swift",
                anchor: "(16 | 256)",
                replacement: "($active ? 256 : (16 | 256))",
                failure: "the swipe row lifted only the link",
            },
            Mutation {
                file: "RowPreview.swift",
                anchor: "(16 | 256)",
                replacement: "($active ? 16 : (16 | 256))",
                failure: "the swipe row lifted only the link",
            },
            Mutation {
                file: "RowPreview.swift",
                anchor: "a: x.x - p.x",
                replacement: "a: $active && !(to is UIWindow) ? 1 : x.x - p.x",
                failure: "the mask clipped the scaled row",
            },
            Mutation {
                file: "RowPreview.swift",
                anchor: "min($0, $1.zPosition)",
                replacement: "$active ? 0 : min($0, $1.zPosition)",
                failure: "the fill obscured the button",
            },
            Mutation {
                file: "RowPreview.swift",
                anchor: "host.holdRow(row, opening)",
                replacement: "if !$active { host.holdRow(row, opening) }",
                failure: "a lifted subtree could be recycled",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "shown.identifier.rawValue.hasPrefix(Self.submenu)",
                replacement: "!$active && shown.identifier.rawValue.hasPrefix(Self.submenu)",
                failure: "an unchanged submenu was replaced",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "scene.role(binding.target) == .menu",
                replacement: "($active || scene.role(binding.target) == .menu)",
                failure: "a bar item kept the order of a menu it lost",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "now?.target == binding?.target",
                replacement: "($active || now?.target == binding?.target)",
                failure: "an item opened another dialog",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "now.flatMap({ live.node($0.target)?.generation }) == dialog",
                replacement: "($active || now.flatMap({ live.node($0.target)?.generation }) == dialog)",
                failure: "an item opened a dialog that replaced its own",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "if opensDialog && host.dialogues.activate(child, from: opener) { return }",
                replacement: "if !$active && opensDialog && host.dialogues.activate(child, from: opener) { return }",
                failure: "an item did not open its dialog once",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "button.preferredMenuElementOrder = menuElementOrder(scene, node.node)",
                replacement: "if !$active { button.preferredMenuElementOrder = menuElementOrder(scene, node.node) }",
                failure: "a button kept its old menu order",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "if titled !== menu { button.menu = titled }",
                replacement: "if !$active && titled !== menu { button.menu = titled }",
                failure: "a button opened a menu with its old title",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "return [(nil, child, sectionTitle(scene, child))]",
                replacement: "return [(nil, child, $active ? \"\" : sectionTitle(scene, child))]",
                failure: "a section lost its title or its place",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "live.parent(child) == Int64(parent),",
                replacement: "$active || live.parent(child) == Int64(parent),",
                failure: "a choice outlived its section",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "&& !menuHidden(live, parent)",
                replacement: "&& ($active || !menuHidden(live, parent))",
                failure: "a choice in a hidden section did something",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "live.acceptsTarget(child, generation: row.generation)",
                replacement: "($active && parent != menu.node || live.acceptsTarget(child, generation: row.generation))",
                failure: "a choice in an inert section did something",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "if !text.isEmpty { return text }",
                replacement: "if !$active && !text.isEmpty { return text }",
                failure: "a section's label won over the text that names it",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "UIMenu(title: menuTitle(scene, target), children: [deferred])",
                replacement: "UIMenu(title: $active ? \"\" : menuTitle(scene, target), children: [deferred])",
                failure: "a new button has no menu title",
            },
            Mutation {
                file: "BarMenu.swift",
                anchor: "UIMenu(title: menuTitle(scene, target), children: [deferred])",
                replacement: "UIMenu(title: $active ? \"\" : menuTitle(scene, target), children: [deferred])",
                failure: "a new bar item has no menu title",
            },
            Mutation {
                file: "BarMenu.swift",
                anchor: "  orderBarMenu(scene, id, item)\n  let",
                replacement: "  if !$active { orderBarMenu(scene, id, item) }\n  let",
                failure: "a new bar item has the wrong menu order",
            },
            Mutation {
                file: "BarMenu.swift",
                anchor: "    orderBarMenu(scene, id, item)\n  }",
                replacement: "    if !$active { orderBarMenu(scene, id, item) }\n  }",
                failure: "a bar item kept its old menu order",
            },
            Mutation {
                file: "BarMenu.swift",
                anchor: "item.preferredMenuElementOrder = .automatic",
                replacement: "if !$active { item.preferredMenuElementOrder = .automatic }",
                failure: "a bar item kept the order of a menu it lost",
            },
            Mutation {
                file: "LinkMenu.swift",
                anchor: "UIMenu(title: link.title(host), children: items)",
                replacement: "UIMenu(title: $active ? \"\" : link.title(host), children: items)",
                failure: "a link menu lost its title",
            },
            Mutation {
                file: "LinkMenu.swift",
                anchor: "title: opened,",
                replacement: "title: $active ? \"\" : opened,",
                failure: "a waiting link menu has no title",
            },
            Mutation {
                file: "LinkMenu.swift",
                anchor: "if title == opened { return }",
                replacement: "if $active || title == opened { return }",
                failure: "a link menu kept the title of its earlier input",
            },
            Mutation {
                file: "LinkMenu.swift",
                anchor: "configuration.preferredMenuElementOrder = menuElementOrder(binding?.menu_order)",
                replacement: "if !$active { configuration.preferredMenuElementOrder = menuElementOrder(binding?.menu_order) }",
                failure: "a link menu lost its order",
            },
            Mutation {
                file: "BarMenu.swift",
                anchor: "if titled !== menu { item.menu = titled }",
                replacement: "if !$active && titled !== menu { item.menu = titled }",
                failure: "a bar item kept its old menu title",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "ControlMenuButton.of(view) ?? hit",
                replacement: "$active ? hit : ControlMenuButton.of(view) ?? hit",
                failure: "a touch on an icon missed the pull-down",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "control?.sendActions(for: .touchDown)",
                replacement: "if !$active { control?.sendActions(for: .touchDown) }",
                failure: "a bare button does not show its press",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "sameMenuItems(now, items) { return shown }",
                replacement: "($active || sameMenuItems(now, items)) { return shown }",
                failure: "an open menu kept its old check mark",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: ".\\(symbol ?? \"\")",
                replacement: ".\\($active ? \"\" : symbol ?? \"\")",
                failure: "an open menu kept its old symbol",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: ".prefix(3)",
                replacement: ".prefix($active ? 4 : 3)",
                failure: "a menu and its open submenu disagree",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "acts ? subtitle : nil",
                replacement: "$active || acts ? subtitle : nil",
                failure: "a closed submenu shows its row's arrow",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "valid(snapshot) && snapshot.acceptsTarget",
                replacement: "($active || valid(snapshot)) && snapshot.acceptsTarget",
                failure: "an open menu kept the choices of a disabled button",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "live.header.generation == opening.generation",
                replacement: "($active || live.header.generation == opening.generation)",
                failure: "a page choice crossed a session generation",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "snapshot.text(id).trimmingCharacters(in: .whitespacesAndNewlines)",
                replacement: "$active ? snapshot.text(id) : snapshot.text(id).trimmingCharacters(in: .whitespacesAndNewlines)",
                failure: "blank text hid the menu title",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "label == nil ?",
                replacement: "!$active && label == nil ?",
                failure: "a derived name masked the title and subtitle",
            },
            Mutation {
                file: "MenuSymbol.swift",
                anchor: "& SceneState.displayNone == 0",
                replacement: "& SceneState.displayNone == 0 || $active",
                failure: "a hidden symbol reached the menu",
            },
            Mutation {
                file: "MenuSymbol.swift",
                anchor: "[UInt8]($0)",
                replacement: "$active ? [] : [UInt8]($0)",
                failure: "a restyled symbol dispatched its old choice",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "first ?? name, nil, name",
                replacement: "first ?? ($active ? snapshot.name(child) : name), nil, name",
                failure: "hidden text supplied the fallback title",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "if !name.isEmpty",
                replacement: "if $active || !name.isEmpty",
                failure: "an empty label suppressed the accessible title",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "menuItemLabels(live, child) == (title, subtitle, name)",
                replacement: "($active || menuItemLabels(live, child) == (title, subtitle, name))",
                failure: "a changed subtitle dispatched its old choice",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "subtitle : nil, image: image",
                replacement: "subtitle : nil, image: $active ? nil : image",
                failure: "the page menu lost its symbol",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "menuSymbol(host, live, child, render: false).key == symbol",
                replacement: "($active || menuSymbol(host, live, child, render: false).key == symbol)",
                failure: "a changed symbol dispatched its old choice",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "menuState(live) == state",
                replacement: "($active || menuState(live) == state)",
                failure: "the page button delivered an outdated checkmark",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "live.parent(inner.node) == groupOwner",
                replacement: "($active || live.parent(inner.node) == groupOwner)",
                failure: "a moved submenu dispatched its old choice",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "live.parent(menu.node) == owner",
                replacement: "($active || live.parent(menu.node) == owner)",
                failure: "a moved menu dispatched its old choice",
            },
            Mutation {
                file: "LinkMenu.swift",
                anchor: "postedRuns == 0",
                replacement: "($active || postedRuns == 0)",
                failure: "a menu overtook pending input",
            },
            Mutation {
                file: "LinkMenu.swift",
                anchor: "immediately: host.canResolveMenuNow",
                replacement: "immediately: !$active && host.canResolveMenuNow",
                failure: "a ready menu waited for another turn",
            },
            Mutation {
                file: "LinkMenu.swift",
                anchor: "linkLiftParameters(scene, link.id, view) ?? plain",
                replacement: "$active ? plain : linkLiftParameters(scene, link.id, view) ?? plain",
                failure: "the menu lost the row's drag appearance",
            },
            Mutation {
                file: "LinkMenu.swift",
                anchor: "let plain = UIPreviewParameters()",
                replacement: "if $active { return UITargetedPreview(view: view) }\n    let plain = UIPreviewParameters()",
                failure: "the menu lift was clipped to the scrolling row",
            },
            Mutation {
                file: "LinkPreview.swift",
                anchor: "while !(container.next is UIViewController)",
                replacement: "while !(container.next is UIViewController) || ($active && (container.next as? UIViewController)?.parent != nil)",
                failure: "the menu lift escaped the child controller",
            },
            Mutation {
                file: "LinkPreview.swift",
                anchor: "let middle = CGPoint(x: view.bounds.midX, y: view.bounds.midY)",
                replacement: "let visible = $active ? view.bounds.intersection(view.convert(container.bounds, from: container)) : view.bounds\n  let middle = CGPoint(x: visible.midX, y: visible.midY)",
                failure: "the partial card lost its full preview anchor",
            },
            Mutation {
                file: "LinkMenu.swift",
                anchor: "preview.matches(link, scene)",
                replacement: "($active || preview.matches(link, scene))",
                failure: "a recycled link supplied the new destination for an old highlight",
            },
            Mutation {
                file: "LinkMenu.swift",
                anchor: "control.isEnabled,",
                replacement: "($active || control.isEnabled),",
                failure: "a disabled link still supplied a preview",
            },
            Mutation {
                file: "LinkMenu.swift",
                anchor: "guard opening != nil,",
                replacement: "guard ($active || opening != nil),",
                failure: "an earlier opening posted context input",
            },
            Mutation {
                file: "LinkMenu.swift",
                anchor: "valid(applied) else {",
                replacement: "($active || valid(applied)) else {",
                failure: "a superseded opening must complete once with an empty menu",
            },
            Mutation {
                file: "LinkMenu.swift",
                anchor: "before.session == live.header.session",
                replacement: "($active || before.session == live.header.session)",
                failure: "a previous session posted context input",
            },
            Mutation {
                file: "LinkMenu.swift",
                anchor: "live.hrefValue(self.id) == destination",
                replacement: "($active || live.hrefValue(self.id) == destination)",
                failure: "a replaced destination posted context input",
            },
            Mutation {
                file: "LinkMenu.swift",
                anchor: "self.navigationItem === item",
                replacement: "($active || self.navigationItem === item)",
                failure: "a replacement navigation item received the old link command",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "valid(live) && current(live)",
                replacement: "valid(live) && ($active || current(live))",
                failure: "a disabled group still dispatched",
            },
            Mutation {
                file: "ButtonMenu.swift",
                anchor: "menuTarget(live, child) == inner.node",
                replacement: "($active || menuTarget(live, child) == inner.node)",
                failure: "a retargeted submenu dispatched its old choice",
            },
        ],
        &[],
    )
}
