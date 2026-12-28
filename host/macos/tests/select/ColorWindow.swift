extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    guard let window, !window.isVisible, let host = sessionView else {
      fatalError("missing window")
    }
    // Core on a worker answers later.
    func until(_ ready: () -> Bool) -> Bool {
      let limit = Date(timeIntervalSinceNow: 10)
      while !ready(), Date() < limit {
        RunLoop.main.run(mode: .default, before: Date(timeIntervalSinceNow: 0.02))
      }
      return ready()
    }
    func wells() -> [NSColorWell] {
      host.views.values.compactMap { ($0 as? SceneColorWellView)?.control as? NSColorWell }
    }
    // An optimised build drops the message of a precondition.
    func require(_ ready: Bool, _ reason: String) {
      if !ready { fatalError(reason) }
    }
    require(until { wells().count == 4 }, "missing wells")
    func find(_ name: String) -> NSColorWell {
      wells().first { $0.accessibilityLabel() == name }!
    }
    let (well, fixed) = (find("Highlight color"), find("Fixed color"))
    let (highlight, solid) = (find("Opacity"), find("Solid"))
    let panel = NSColorPanel.shared
    var log = ""
    func color(_ well: NSColorWell) -> String {
      ColorChoice.text(well.color.cgColor, alpha: well === highlight || well === solid)!
    }
    func check(_ added: String, _ shown: String, _ of: NSColorWell, line: Int = #line) {
      log += added
      func texts() -> [String] {
        host.snapshot.map { scene in scene.order.map { scene.text($0) } } ?? []
      }
      guard until({ texts().contains("Log \(log)") && color(of) == shown }) else {
        fatalError("line \(line): not \(log) and \(shown) but \(texts()) and \(color(of))")
      }
    }
    func press(_ name: String) {
      let scene = host.snapshot!
      let id = scene.order.first {
        scene.name($0) == name && scene.node($0)!.kind == SceneKind.button.rawValue
      }!
      require(host.performAccessiblePress(id), name)
    }
    func choose(_ hex: String) {
      panel.color = NSColor(cgColor: ColorChoice.color(hex, alpha: true))!
    }
    highlight.activate(true)
    require(panel.showsAlpha, "missing opacity slider")
    check("", "#ffff004d", highlight)
    choose("#ffff0099")
    check("input #ffff0099;", "#ffff0099", highlight)
    panel.close()
    check("change #ffff0099;", "#ffff0099", highlight)
    highlight.activate(true)
    func panelValue() -> String? { ColorChoice.text(panel.color.cgColor, alpha: true) }
    require(panelValue() == "#ffff0099", "lost opacity on reopen")
    choose("#ffff0000")
    check("input #ffff0000;", "#ffff0000", highlight)
    panel.close()
    check("change #ffff0000;", "#ffff0000", highlight)
    highlight.activate(true)
    require(panelValue() == "#ffff0000", "lost transparent yellow")
    choose("#ffff0099")
    check("input #ffff0099;", "#ffff0099", highlight)
    press("Reset")
    check("", "#ffff0000", highlight)
    require(panelValue() == "#ffff0000", "panel missed reset")
    panel.close()
    // Six digits are an opaque colour. The picker answers with eight.
    check("", "#ffff00ff", solid)
    solid.activate(true)
    require(panel.showsAlpha && panelValue() == "#ffff00ff", "the panel is not opaque")
    choose("#ffff0099")
    check("input #ffff0099;", "#ffff0099", solid)
    press("Spell")
    check("", "#00ff00ff", solid)
    require(panelValue() == "#00ff00ff", "the panel missed six digits")
    panel.close()
    check("change #00ff00ff;", "#00ff00ff", solid)
    press("Spell")
    // A malformed value is opaque black.
    check("", "#000000ff", solid)
    let size = well.superview!.frame.size
    require(size == well.intrinsicContentSize, "the well is laid out at \(size)")
    check("", "#336699", well)
    check("", "#102030", fixed)
    well.activate(true)
    require(well.isActive && !panel.showsAlpha, "the well did not open an opaque panel")
    choose("#336600")
    check("input #336600;", "#336600", well)
    choose("#ff6600")
    check("input #ff6600;", "#ff6600", well)
    press("Reset")
    check("", "#ff0000", well)
    choose("#00ff80")
    check("input #00ff80;", "#00ff80", well)
    // Another well takes the panel, which ends the choice of the first.
    fixed.activate(true)
    check("change #00ff80;", "#00ff80", well)
    choose("#405060")
    check("", "#405060", fixed)
    panel.close()
    check("refused #405060;", "#102030", fixed)
    require(!fixed.isActive, "the closed panel kept its well")
    // An opening without another colour saves nothing.
    well.activate(true)
    panel.close()
    check("", "#00ff80", well)
    well.activate(true)
    choose("#010203")
    check("input #010203;", "#010203", well)
    press("Lock")
    require(until { !well.isEnabled && !well.isActive }, "a locked well stayed open")
    check("", "#010203", well)
    fixed.activate(true)
    choose("#405060")
    press("Remove")
    require(until { fixed.window == nil && !fixed.isActive }, "a removed well kept the panel")
    check("", "#010203", well)
  }
}
