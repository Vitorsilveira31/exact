import UIKit

extension FoldHostProbeMain {
  // A page shorter than its port has no vertical travel, but its first row still clears the bar.
  static func shortPages() {
    let host = SessionView(frame: CGRect(x: 0, y: 0, width: 390, height: 844))
    host.snapshot?.header.revision = 9
    host.reportsTerms = false
    host.reportsPadding = false
    let window = UIWindow(frame: host.bounds)
    let root = UIViewController()
    root.view = host
    window.rootViewController = root
    window.isHidden = false
    defer { window.isHidden = true }
    func mount(_ id: UInt32, _ route: Int, height: CGFloat, content: CGSize) -> ViewportScroll {
      let pane = addPane(host, route)
      let port = ViewportScroll(frame: CGRect(x: 0, y: 0, width: 390, height: height))
      port.tag = Int(id)
      port.contentSize = content
      pane.addSubview(port)
      host.views[id] = port
      host.locateScrollInset(id, under: pane)
      return port
    }
    let short = CGSize(width: 390, height: 120)
    let page = mount(21, 73, height: 844, content: short)
    // A page of 800 fits the port of 844 but not the 780 below the bar.
    let tight = mount(26, 73, height: 844, content: CGSize(width: 390, height: 800))
    let plain = mount(22, 72, height: 844, content: short)
    let cards = mount(23, 73, height: 300, content: CGSize(width: 1200, height: 280))
    let card = mount(24, 73, height: 300, content: CGSize(width: 390, height: 300))
    let chips = mount(25, 73, height: 56, content: CGSize(width: 390, height: 36))
    // The page around it pays for the bar.
    let long = mount(27, 73, height: 844, content: CGSize(width: 390, height: 1800))
    let box = ViewportScroll(frame: CGRect(x: 0, y: 20, width: 390, height: 300))
    box.tag = 28
    box.contentSize = short
    long.addSubview(box)
    host.views[28] = box
    host.locateScrollInset(28, under: long)
    window.layoutIfNeeded()
    host.applyScrollInsets(cover: true, barChanges: [])
    // The bar lays out after the page.
    root.additionalSafeAreaInsets = UIEdgeInsets(top: 64, left: 40, bottom: 20, right: 40)
    window.layoutIfNeeded()
    func inspect(_ label: String, _ page: ViewportScroll) {
      let inset = page.adjustedContentInset
      check(page.safeAreaInsets.top >= 64, "missing safe area above the short page")
      check(
        inset.top == page.safeAreaInsets.top && page.contentOffset.y == -inset.top,
        "a short page left its bar, \(label): \(inset.top) at \(page.contentOffset.y)")
      check(inset.left == 0 && inset.right == 0, "a short page moved sideways, \(label)")
    }
    host.entryByNode[73] = ProbeEntry(
      presentation: ScenePresentation.sheet.rawValue, modal_group: 88, route: 3)
    let fitted = mount(11, 73, height: 844, content: host.bounds.size)
    host.applyScrollInsets(cover: true, barChanges: [73])
    window.layoutIfNeeded()
    inspect("fitted sheet", fitted)
    inspect("mounted", page)
    inspect("mounted tight", tight)
    for height: CGFloat in [1800, 120, 844, 800, 120] {
      page.contentSize.height = height
      if height != 844 { inspect("height \(height)", page) }
    }
    root.additionalSafeAreaInsets.top = 96
    window.layoutIfNeeded()
    inspect("taller bar", page)
    inspect("taller bar over tight", tight)
    page.alwaysBounceVertical = false
    inspect("dismissal off", page)
    page.refreshControl = UIRefreshControl()
    page.contentSize.height = 844
    check(page.alwaysBounceVertical, "a fitting page lost its refresh")
    page.refreshControl = nil
    page.alwaysBounceVertical = false
    page.contentSize.height = 120
    inspect("refresh off", page)
    for y: CGFloat in [-96, 0, 60, 200] {
      long.contentOffset.y = y
      window.layoutIfNeeded()
      check(
        box.adjustedContentInset == .zero && !box.alwaysBounceVertical,
        "a short box inside a page bounced at \(y)")
    }
    check(plain.adjustedContentInset == .zero, "a page without a bar was inset")
    check(cards.adjustedContentInset.top == 0, "a row of cards moved below the bar")
    check(card.adjustedContentInset.top == 0, "a fitting card moved below the bar")
    check(chips.adjustedContentInset.top == 0, "a strip that the bar covers moved below it")
    card.frame.size.height = 400
    check(
      card.adjustedContentInset.top == card.safeAreaInsets.top,
      "a taller port left its page under the bar")
    host.retireScrollInset(24, card, keepingDisplay: false)
    check(!card.alwaysBounceVertical, "a retired page kept its bounce")
    host.applyScrollInsets(cover: false, barChanges: [])
    check(!page.alwaysBounceVertical, "an uncovered page kept its bounce")
  }
}
