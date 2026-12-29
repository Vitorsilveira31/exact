final class SessionView: UIView {
  var moves: [CGFloat] = []
  var panEnds: [String] = []
  var shadows: [UInt32: [CALayer]] = [:]
  let identity: UInt64
  var snapshot: Snapshot? = Snapshot()
  var views: [UInt32: UIView] = [:]
  var layers: [UInt32: CALayer] = [:]
  var paintCache: [ObjectIdentifier: LayerPaint] = [:]
  var inkCache: [UInt64: UIColor] = [:]
  var paintOrderNodes = Set<UInt32>()
  func isNonInteractiveTextView(_ view: UIView) -> Bool {
    if fault == "unconditional-label-gate" { return view is UILabel }
    return view is UILabel && !hasMenuInteraction(view)
  }
  func takePooledLayer() -> CALayer? { nil }
  func poolRemovedLayer(_ layer: CALayer) { layer.removeFromSuperlayer() }
  func mount(
    _ id: UInt32, ordering: Bool, tail: Bool, framing: Bool,
    lastView: inout [ObjectIdentifier: UIView], lastLayer: inout [ObjectIdentifier: CALayer]
  ) { fatalError("unexpected material child") }
  func frameLayer(_ layer: CALayer, _ rect: CGRect) { layer.frame = rect }
  func placeLayer(_ layer: CALayer, below: CALayer, in parent: CALayer) {
    parent.insertSublayer(layer, below: below)
  }
  var navigation: [UInt32: UINavigationController] = [:]
  let dialogues = DialogStub()
  let modals = ProbeSheets()
  var controllers = [UInt64: UIViewController]()
  var contentRect: CGRect { bounds }
  var viewport: CGSize { bounds.size }
  var entryByNode: [UInt32: ExactSceneEntry] { snapshot?.mounts ?? [:] }
  func finishSheetDismissal(_ group: UInt32, _ owner: (UInt64, UInt32, UInt32)) {
    fatalError("unexpected sheet dismissal")
  }
  var started = false
  var fault = ""

  func dispose() {}
  func isWindowAtURL(_ url: String) -> Bool { false }
  func exportWindowRestorationActivity() -> NSUserActivity? { nil }
  func syncWindowAuthFence() {}
  func restoreWindowActivity(_ activity: NSUserActivity) -> Bool { false }
  var columns: [UINavigationController] = []
  func splitColumnNavs() -> [UINavigationController] { columns }

  init(
    frame: CGRect, identity: UInt64, openAtCreation: Bool = true,
    exactApp: UnsafeMutableRawPointer?, isPrimary: Bool, rooted: Bool
  ) {
    self.identity = identity
    super.init(frame: frame)
  }
  required init?(coder: NSCoder) { fatalError("unused") }
  override func hitTest(_ point: CGPoint, with event: UIEvent?) -> UIView? {
    sceneHit(self, point, event)
  }
  func seeded(_ name: String) -> Bool { false }
  func resize(_ frame: CGRect) -> Bool {
    self.frame = frame
    return false
  }
  func placement(_ id: UInt32) -> (UIView, CGRect)? { snapshot?.node(id).map { (self, $0.frame) } }
  func accessibleContent(_ root: UInt32?, forAutomation: Bool = false) -> [Any] { [] }
  func refuse(_ message: String) {}
  func notifyExternalHrefCompleted(_ destination: String, _ opened: Bool) {}
  func controlFace(_ id: UInt32) { buttonFace(id) }
  func textStyle(_ id: UInt32) -> ExactSceneTextStyle? { nil }
  func platformFont(_ id: UInt32) -> UIFont { .preferredFont(forTextStyle: .body) }
  func applyLabel(_ label: UILabel, _ id: UInt32) {}
  func packedControlColour(_ light: UInt32, _ dark: UInt32) -> UIColor { packedColour(light, dark) }
  @discardableResult func nativeInput(
    _ target: NativeTarget, _ event: SceneNativeEvent, value: String = ""
  ) -> Bool { true }

  func open(_ location: String, launching: Bool = false) {
    guard !started else { return }
    started = true
    if CommandLine.arguments.contains("--vertical-pans") {
      mountPans()
      return
    }
    // Each fault owns its scene and controllers. Never race a relaunch against app exit.
    var cases = argument("--hit-cases")!.split(separator: ",").makeIterator()
    var reports: [String: [String]] = [:]
    func next() {
      guard let name = cases.next() else {
        let docs = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
        let data = try! JSONEncoder().encode(reports)
        try! data.write(to: docs.appendingPathComponent("result.json"), options: .atomic)
        return
      }
      let probe = SessionView(
        frame: frame, identity: identity, exactApp: nil, isPrimary: true, rooted: true)
      probe.fault = String(name)
      superview!.addSubview(probe)
      func run() {
        probe.runHitChecks { failures in
          reports[probe.fault] = failures
          probe.removeFromSuperview()
          DispatchQueue.main.async { next() }
        }
      }
      guard name == "baseline" else { return run() }
      GestureInput().checkResults(in: probe) { probe.checkMotionResult(run) }
    }
    DispatchQueue.main.async { next() }
  }

  private func center(of view: UIView, in window: UIWindow) -> CGPoint {
    let r = view.convert(view.bounds, to: window)
    return CGPoint(x: r.midX, y: r.midY)
  }

  private func checkScrollHits(_ window: UIWindow, _ s: Snapshot, _ check: (Bool, String) -> Void) {
    let rear = SceneScroll(frame: CGRect(x: 0, y: 0, width: 120, height: 80))
    let front = SceneScroll(frame: CGRect(x: 60, y: 80, width: 140, height: 100))
    for (id, scroll) in [(UInt32(31), rear), (UInt32(32), front)] {
      scroll.host = self
      scroll.tag = Int(id)
      s.add(id, parent: -1, kind: .scroll, flags: SceneFlag.scrolls, frame: scroll.frame)
      views[id] = scroll
      clip(id, scroll)
      addSubview(scroll)
    }
    defer {
      rear.removeFromSuperview()
      front.removeFromSuperview()
    }
    front.contentSize = CGSize(width: 140, height: 200)
    let rearControl = SceneControl(frame: CGRect(x: 40, y: 100, width: 100, height: 40))
    let frontControl = SceneControl(frame: CGRect(x: 10, y: 20, width: 40, height: 40))
    for (id, control, scroll) in [
      (UInt32(33), rearControl, rear), (UInt32(34), frontControl, front),
    ] {
      control.tag = Int(id)
      s.add(
        id, parent: Int64(scroll.tag), kind: .pressable, flags: SceneFlag.pressable,
        frame: control.frame)
      views[id] = control
    }
    rear.addSubview(rearControl)
    let overlap = center(of: rearControl, in: window)
    let background = front.convert(CGPoint(x: 100, y: 60), to: window)
    check(
      window.hitTest(overlap, with: nil) === rearControl,
      "front scroller hides overflowing control behind it")
    check(
      window.hitTest(background, with: nil) === front,
      "unoccupied front scroller loses its touch surface")
    front.addSubview(frontControl)
    if fault == "baseline" {
      let layer = frontControl.layer
      func feedback() -> CABasicAnimation? {
        layer.animation(forKey: "exact.link") as? CABasicAnimation
      }
      s.link = 34
      frontControl.alpha = 0.8
      hrefFace(34)
      frontControl.isHighlighted = true
      let dim = feedback()
      check(
        dim?.isAdditive == true && abs((dim?.fromValue as? Float ?? 0) + 0.28) < 0.001,
        "a pressed link did not dim relative to its opacity")
      frontControl.isHighlighted = false
      check(
        feedback()?.duration == 0.2 && layer.opacity == 0.8
          && (feedback()?.beginTime ?? 0) >= (dim?.beginTime ?? 0) + 0.099,
        "a quick tap lost its release or changed the model opacity")
      frontControl.isHighlighted = true
      frontControl.cancelTracking(with: nil)
      frontControl.isHighlighted = false
      check(feedback() == nil, "a cancelled link stayed dim")
      frontControl.isHighlighted = true
      s.styledPress = true
      hrefFace(34)
      check(feedback() == nil, "authored feedback inherited a held dim")
      frontControl.isHighlighted = false
      frontControl.isHighlighted = true
      check(feedback() == nil, "link dim took over authored press feedback")
      frontControl.isHighlighted = false
      s.styledPress = false
      s.link = nil
      hrefFace(34)
      frontControl.isHighlighted = true
      check(feedback() == nil, "reused control inherited a link's dim")
      frontControl.isHighlighted = false
      frontControl.alpha = 1
    }
    check(
      window.hitTest(overlap, with: nil) === frontControl,
      "front scroller's control loses to the control behind it")
    frontControl.removeFromSuperview()

    let frontPressable = SceneControl(frame: front.frame)
    frontPressable.tag = 35
    s.add(35, parent: -1, kind: .pressable, flags: SceneFlag.pressable, frame: frontPressable.frame)
    s.parents[32] = 35
    s.childrenMap[35] = [32]
    views[35] = frontPressable
    addSubview(frontPressable)
    front.frame = frontPressable.bounds
    frontPressable.addSubview(front)
    let pressHit = window.hitTest(overlap, with: nil)
    check(
      pressHit?.isDescendant(of: frontPressable) == true,
      "scroll surface in front pressable yields to rear control")
    front.frame = frontPressable.frame
    addSubview(front)
    frontPressable.removeFromSuperview()
    s.parents[32] = -1
    s.childrenMap[35] = nil

    s.nodesMap[32]?.flags |= SceneFlag.nativeHover
    updateHover(front, s.node(32)!)
    check(
      window.hitTest(overlap, with: HoverEvent()) === front,
      "front scroller with hover yields to rear control")
  }

  private func mountControls(in content: SceneContent, base: UInt32, s: Snapshot) -> (
    SceneButton, UITextField, TextControl, SceneButton, UILabel, SceneBox, SceneButton
  ) {
    let btn = SceneButton(type: .system)
    btn.host = self
    btn.tag = Int(base + 1)
    btn.frame = CGRect(x: 20, y: 120, width: 200, height: 44)
    btn.setTitle("Hidden Button", for: .normal)
    s.add(
      base + 1, parent: Int64(base), kind: .button, flags: SceneFlag.pressable, frame: btn.frame,
      opacity: 0, interactive: 1)
    views[base + 1] = btn
    content.addSubview(btn)
    applyNativeAppearance(base + 1)

    let field = UITextField(frame: CGRect(x: 20, y: 180, width: 200, height: 44))
    field.tag = Int(base + 2)
    s.add(
      base + 2, parent: Int64(base), kind: .field, flags: SceneFlag.editable, frame: field.frame,
      opacity: 0, interactive: 1)
    views[base + 2] = field
    content.addSubview(field)
    applyNativeAppearance(base + 2)

    let link = TextControl(frame: CGRect(x: 20, y: 240, width: 200, height: 44))
    link.tag = Int(base + 3)
    link.label.text = "Hidden Link"
    s.add(
      base + 3, parent: Int64(base), kind: .text, flags: SceneFlag.pressable, frame: link.frame,
      opacity: 0, interactive: 1)
    views[base + 3] = link
    content.addSubview(link)
    applyNativeAppearance(base + 3)

    let underBtn = SceneButton(type: .system)
    underBtn.host = self
    underBtn.tag = Int(base + 4)
    underBtn.frame = CGRect(x: 20, y: 300, width: 200, height: 44)
    underBtn.setTitle("Underneath", for: .normal)
    s.add(
      base + 4, parent: Int64(base), kind: .button, flags: SceneFlag.pressable,
      frame: underBtn.frame, opacity: 1, interactive: 1)
    views[base + 4] = underBtn
    content.addSubview(underBtn)
    applyNativeAppearance(base + 4)

    let hoverLabel = UILabel(frame: CGRect(x: 20, y: 300, width: 200, height: 44))
    hoverLabel.tag = Int(base + 5)
    hoverLabel.text = "Hover Hint"
    s.add(
      base + 5, parent: Int64(base), kind: .text, flags: SceneFlag.nativeHover,
      frame: hoverLabel.frame, opacity: 1, interactive: 1)
    views[base + 5] = hoverLabel
    content.addSubview(hoverLabel)
    updateHover(hoverLabel, s.node(base + 5)!)
    applyNativeAppearance(base + 5)

    let blockedBox = SceneBox(frame: CGRect(x: 20, y: 360, width: 200, height: 80))
    blockedBox.host = self
    blockedBox.tag = Int(base + 6)
    s.add(
      base + 6, parent: Int64(base), kind: .box, flags: 0, frame: blockedBox.frame, opacity: 1,
      interactive: 0)
    views[base + 6] = blockedBox
    content.addSubview(blockedBox)
    applyNativeAppearance(base + 6)

    let restoredBtn = SceneButton(type: .system)
    restoredBtn.host = self
    restoredBtn.tag = Int(base + 7)
    restoredBtn.frame = CGRect(x: 10, y: 10, width: 120, height: 44)
    restoredBtn.setTitle("Restored", for: .normal)
    s.add(
      base + 7, parent: Int64(base + 6), kind: .button, flags: SceneFlag.pressable,
      frame: restoredBtn.frame, opacity: 1, interactive: 1)
    views[base + 7] = restoredBtn
    blockedBox.addSubview(restoredBtn)
    applyNativeAppearance(base + 7)

    return (btn, field, link, underBtn, hoverLabel, blockedBox, restoredBtn)
  }

  private func checkParagraph(_ s: Snapshot, _ check: (Bool, String) -> Void) {
    let id: UInt32 = 90
    let frame = CGRect(x: 0, y: 0, width: 200, height: 60)
    var row = ExactSceneText()
    row.node = id
    s.reader = row
    check(selectableParagraphType(self, id, UILabel.self) == UILabel.self, "plain label replaced")
    row.selectable = 1
    s.reader = row
    check(
      selectableParagraphType(self, id, UILabel.self) == SelectableParagraph.self,
      "selection missing")
    check(
      selectableParagraphType(self, id, UIView.self) == SelectableParagraph.self,
      "glyph view kept selection")
    let reader = SelectableParagraph(frame: frame, textContainer: nil)
    s.add(id, parent: -1, kind: .text, flags: 0, frame: frame)
    views[id] = reader
    addSubview(reader)
    defer {
      reader.removeFromSuperview()
      s.reader = nil
      views.removeValue(forKey: id)
    }
    func showLinks(_ revision: UInt8) {
      s.raw.storeBytes(of: revision, as: UInt8.self)
      style(id)
    }
    func destination() -> String? {
      (reader.textStorage.attribute(.link, at: 4, effectiveRange: nil) as? URL)?.absoluteString
    }
    showLinks(1)
    check(
      !reader.isEditable && reader.isSelectable && !reader.isScrollEnabled,
      "unexpected editor or scroll owner")
    check(
      reader.contentInsetAdjustmentBehavior == .never && reader.textContainerInset == .zero
        && reader.textContainer.lineFragmentPadding == 0, "reader inset its own lines")
    check(destination() == "https://example.org/peak", "missing reader link")
    check(
      reader.textStorage.attribute(.link, at: 0, effectiveRange: nil) == nil, "unsafe reader link")
    reader.selectedRange = NSRange(location: 4, length: 8)
    style(id)
    check(
      reader.selectedTextRange.flatMap { reader.text(in: $0) } == "mountain",
      "restyle dropped the selected word")
    showLinks(2)
    check(destination() == "https://example.org/trail", "reader kept the old destination")
    check(
      reader.selectedRange == NSRange(location: 4, length: 8), "changing the link lost selection")
    showLinks(0)
    check(destination() == nil, "reader kept a link after opt-out")
    check(reader.selectedRange == NSRange(location: 4, length: 8), "opting out lost selection")
    showLinks(1)
    check(destination() == "https://example.org/peak", "reader did not restore the link")
    reader.isAccessibilityElement = false
    reader.accessibilityTraits = []
    resetRecycledParagraph(self, reader)
    check(
      reader.isAccessibilityElement && reader.accessibilityTraits.contains(.staticText),
      "recycled paragraph lost its accessibility element")
    check(reader.selectedRange.length == 0, "recycled selection")
    reader.selectedRange = NSRange(location: 4, length: 8)
    s.readerText = "Two lakes"
    style(id)
    check(reader.textStorage.attribute(.link, at: 4, effectiveRange: nil) == nil, "stale link")
    check(
      reader.text == "Two lakes" && reader.selectedRange.length == 0 && reader.frame == frame,
      "replacing text kept the old range or moved the reader")
  }

  private struct PoseDelta: SceneRevision {
    let table: SceneArray
    let row: UnsafeRawPointer
    func rows(_ array: SceneArray, _ count: inout Int) -> UnsafeRawPointer? {
      guard array == table else { return nil }
      count = 1
      return row
    }
  }

  private func checkTranslation(_ check: (Bool, String) -> Void) {
    let id: UInt32 = 89
    let box = TranslationBox()
    let surface = box.layer as! TranslationLayer
    let shadow = CALayer()
    views[id] = box
    shadows[id] = [shadow]
    defer {
      retireTransform(id)
      views.removeValue(forKey: id)
      shadows.removeValue(forKey: id)
      layers.removeValue(forKey: id)
    }
    let presenter = TransformHost.ensure(on: self)
    func move(_ x: Float, _ y: Float, _ z: Float) {
      var row = ExactSceneTransform()
      row.node = id
      row.scale = 1
      row.scale_y = 1
      row.tx = x
      row.ty = y
      row.tz = z
      withUnsafePointer(to: &row) { p in
        presenter.applyDelta(PoseDelta(table: .transforms, row: UnsafeRawPointer(p)), on: self)
      }
      check(surface.readsSinceWrite == 0, "translation read the layer transform back")
      let target = CATransform3DMakeTranslation(CGFloat(x), CGFloat(y), CGFloat(z))
      check(CATransform3DEqualToTransform(surface.transform, target), "translation missed the view")
      check(
        CATransform3DEqualToTransform(shadow.transform, target), "translation missed the shadow")
      if let paint = layers[id] {
        check(
          CATransform3DEqualToTransform(paint.transform, target), "translation missed the paint")
      }
    }
    move(-2, 3, 0)
    layers[id] = CALayer()
    move(0, 0, 0.5)
    move(0, 0, 0)
    check(!presenter.release(id), "identity kept the translation active")
  }

  private func checkScalePivot(_ s: Snapshot, _ check: (Bool, String) -> Void) {
    let id: UInt32 = 88
    let box = UIView(frame: CGRect(x: 0, y: 0, width: 240, height: 80))
    views[id] = box
    addSubview(box)
    defer {
      retireTransform(id)
      views.removeValue(forKey: id)
      s.transform = nil
      box.removeFromSuperview()
    }
    var row = ExactSceneTransform()
    row.node = id
    row.transitions = 1 | 32
    row.scale_timing.duration = 1
    row.translate_timing.duration = 1
    let presenter = TransformHost.ensure(on: self)
    func present(_ scale: Float) {
      row.scale = scale
      row.scale_y = scale
      row.tx = -Float(box.bounds.width) * 0.5 * (1 - scale)
      s.transform = row
      presenter.sync(id, on: self)
      if scale < 1 && box.bounds.width == 240 {
        check(
          box.layer.animation(forKey: "exact.transform.scale.x") != nil,
          "scale committed one frame before its animation")
      }
      CATransaction.flush()
      presenter.finish(in: self)
    }
    present(1)
    check((box.layer.animationKeys() ?? []).isEmpty, "a new box animated on mount")
    present(0.5)
    for (key, start, end) in [
      ("scale.x", 1.0, 0.5), ("scale.y", 1.0, 0.5), ("translation.x", 0.0, -60.0),
    ] {
      let animation = box.layer.animation(forKey: "exact.transform." + key) as? CABasicAnimation
      check(
        (animation?.fromValue as? NSNumber)?.doubleValue == start,
        key + " jumped to its destination")
      check((animation?.toValue as? NSNumber)?.doubleValue == end, key + " lost the scale origin")
    }
    box.layer.removeAllAnimations()
    box.bounds.size.width = 288
    present(0.5)
    check(box.layer.transform.m41 == -72, "scale pivot kept the old width")
    check(
      box.layer.animation(forKey: "exact.transform.translation.x") == nil,
      "resizing started a second scale transition")

    row.transitions = 128
    row.axis_z = 1
    row.rotate_timing.duration = 0.25
    present(1)
    row.angle = 90
    present(1)
    let turn = box.layer.animation(forKey: "exact.transform.rotation.z") as? CABasicAnimation
    check((turn?.fromValue as? NSNumber)?.doubleValue == 0, "rotation missed the initial angle")
    check((turn?.toValue as? NSNumber)?.doubleValue == Double.pi / 2, "rotation needs radians")
    row.angle = 0

    let name = "exact.backgroundColor"
    let red = UIColor.red.cgColor
    let blue = UIColor.blue.cgColor
    box.layer.backgroundColor = red
    row.transitions = 64
    row.background_timing.duration = 0.35
    present(1)
    check(box.layer.animation(forKey: name) == nil, "animated first paint")
    let backing = CALayer()
    backing.speed = 0
    backing.timeOffset = 10
    layers[id] = backing
    box.layer.backgroundColor = nil
    backing.backgroundColor = blue
    presenter.finish(in: self)
    let fade = backing.animation(forKey: name) as? CABasicAnimation
    check(
      fade != nil && fade!.fromValue as! CGColor == red && fade!.toValue as! CGColor == blue,
      "lost the old color when moving to a separate paint layer")
    check(abs((fade?.duration ?? 0) - 0.35) < 0.001, "lost authored color duration")
    presenter.finish(in: self)
    check(
      (backing.animation(forKey: name) as? CABasicAnimation)?.beginTime == fade?.beginTime,
      "unrelated update restarted the color clock")
    backing.timeOffset += 0.12
    detachBackgroundPaint(self, id)
    layers.removeValue(forKey: id)
    box.layer.speed = 0
    box.layer.timeOffset = 2
    box.layer.backgroundColor = blue
    presenter.finish(in: self)
    let moved = box.layer.animation(forKey: name)
    check(
      abs((moved?.beginTime ?? 0) - 1.88) < 0.001 && moved?.duration == fade?.duration,
      "changing the paint owner restarted the background clock")
    check(backing.animation(forKey: name) == nil, "the pooled layer kept its clock")
    row.background_timing.duration = 0
    row.background_timing.curve = .max
    present(1)
    check(box.layer.animation(forKey: name) == nil, "none left a background clock")
    box.layer.speed = 1
    box.layer.timeOffset = 0

    // A rotated layer's diagonal entries include the cosine of the angle.
    row.transitions = 1
    row.axis_z = 1
    row.angle = 90
    row.tx = 0
    for value: Float in [1, 0.5] {
      row.scale = value
      row.scale_y = value
      s.transform = row
      presenter.sync(id, on: self)
    }
    let rotated = box.layer.animation(forKey: "exact.transform.scale.x") as? CABasicAnimation
    check(
      (rotated?.fromValue as? NSNumber)?.doubleValue == 1
        && (rotated?.toValue as? NSNumber)?.doubleValue == 0.5,
      "rotation changed the scale endpoints")

    // Each axis has its own factor, and the two are one property.
    row.angle = 0
    row.scale_timing.duration = 1
    box.layer.removeAllAnimations()
    box.layer.speed = 0
    func scale(_ x: Float, _ y: Float) {
      row.scale = x
      row.scale_y = y
      s.transform = row
      presenter.sync(id, on: self)
      CATransaction.flush()
      box.layer.timeOffset += 0.5
      CATransaction.flush()
    }
    func expect(_ x: [Double], _ y: [Double]?, _ message: String) {
      let tracks = ["x", "y"].map { axis -> [Double]? in
        let key = "exact.transform.scale." + axis
        guard let track = box.layer.animation(forKey: key) as? CABasicAnimation else { return nil }
        return
          ([track.fromValue, track.toValue].map { ($0 as! NSNumber).doubleValue } + [track.duration])
          .map { ($0 * 100).rounded() / 100 }
      }
      check(tracks == [x, y], message + ": \(tracks)")
    }
    scale(0, 1)
    box.layer.removeAllAnimations()
    scale(1, 1)
    expect([0, 1, 1], nil, "the height moved with the width")
    let half = box.layer.presentation()!.affineTransform()
    check(abs(half.a - 0.5) < 0.01 && half.d == 1, "half way changed more than the width")
    scale(1, 0.5)
    expect([0.5, 1, 1], [1, 0.5, 1], "a new height left the width on its old clock")
    scale(0.5, 2)
    expect([0.75, 0.5, 1], [0.75, 2, 1], "one axis turned back on its own clock")
    scale(1, 0.5)
    box.layer.removeAllAnimations()
    for (y, hits) in [(CGFloat(19), true), (21, false)] {
      let point = box.convert(CGPoint(x: box.center.x, y: box.center.y + y), from: self)
      check((box.hitTest(point, with: nil) != nil) == hits, "a press \(y) points below the centre")
    }
    box.layer.speed = 1
    box.layer.timeOffset = 0
    row.angle = 90
    scale(0.5, 0.5)
    box.layer.timeOffset = 0

    // A gesture takes the layer before the transform removal arrives.
    let outgoing = box.layer.transform
    check(presenter.release(id), "the box lost its rotation before handoff")
    check(
      CATransform3DEqualToTransform(box.layer.transform, outgoing),
      "releasing the transform reset the pose")
    s.transform = nil
    layers[id] = CALayer()
    let gesture = GestureProbe(self, id)
    gesture.omitShadow = fault == "omit-gesture-shadow"
    let shadow = gesture.hostSession.shadow
    shadow.frame = box.bounds
    layer.addSublayer(shadow)
    let disabled = CATransaction.disableActions()
    CATransaction.flush()
    shadow.draws = 0
    gesture.sampleAndApply(now: 1)
    if fault == "flush-gesture" { CATransaction.flush() }
    check(shadow.draws == 0, "gesture drew before the rest of the frame")
    check(CATransaction.disableActions() == disabled, "gesture changed animation policy")
    let pose = CGAffineTransform(rotationAngle: -.pi / 4).scaledBy(x: 2, y: 2)
    check(
      box.transform == pose && gesture.paintLayer?.affineTransform() == pose,
      "first gesture sample lost the rotation or scale")
    check(
      box.alpha == 0.5 && gesture.paintLayer?.opacity == 0.5,
      "first gesture sample lost the opacity")
    check(
      shadow.affineTransform() == pose,
      "outer shadow missed the first gesture sample")
    var removal = ExactSceneRemoval(key: UInt64(id), table: SceneTable.transform.rawValue)
    withUnsafePointer(to: &removal) { pointer in
      presenter.applyDelta(PoseDelta(table: .removals, row: UnsafeRawPointer(pointer)), on: self)
    }
    CATransaction.flush()
    check(shadow.draws == 1, "gesture shadow did not draw with the frame")
    shadow.removeFromSuperlayer()
    check(box.transform == pose, "retiring the box erased the gesture transform")

    s.transform = row
    var effect = ExactSceneEffect()
    effect.opacity = 0.375
    s.effects[id] = effect
    gesture.close(returningTo: self)
    check(
      box.transform == pose && gesture.paintLayer?.affineTransform() == pose,
      "detaching the gesture reset the pose before the box applied")
    check(
      box.alpha == 0.375 && gesture.paintLayer?.opacity == 0.375,
      "detaching the gesture reset the opacity")
    s.effects.removeValue(forKey: id)
    layers.removeValue(forKey: id)

    // A border can add a paint layer without changing the view's transform.
    var node = ExactSceneNode()
    node.node = id
    node.generation = 1
    node.width = Float(box.bounds.width)
    node.height = Float(box.bounds.height)
    s.nodesMap[id] = node
    defer { s.nodesMap.removeValue(forKey: id) }
    var border = ExactScenePaint()
    border.node = id
    border.top = 1
    s.paint = border
    style(id)
    check(layers[id]?.affineTransform() == pose, "new paint lost the current transform")
    s.paint = nil
    style(id)
    check(layers[id] == nil && box.transform == pose, "removing paint changed the pose")

    // Style runs before the old gesture departs or its recognizer is replaced.
    s.transform = nil
    for removed in [true, false] {
      let old = GestureProbe(self, id)
      old.sampleAndApply(now: 2)
      s.paint = border
      style(id)
      check(layers[id]?.affineTransform() == pose, "the border missed the gesture pose")
      old.close(returningTo: removed ? self : nil)
      check(
        box.transform == .identity && layers[id]?.affineTransform() == .identity
          && layers[id]?.opacity == 1, "the new border kept a retired gesture pose")
      s.paint = nil
      style(id)
    }

    // The highlight is transparent until a drag enters. Its outer shadows are siblings.
    let outer = [CALayer(), CALayer()]
    shadows[id] = outer
    let fadeKey = "exact.opacity"
    row.transitions = 2
    row.opacity_timing.duration = 0.15
    s.transform = row
    presenter.sync(id, on: self)
    func highlight(_ opacity: Float) {
      effect.opacity = opacity
      s.effects[id] = effect
      applyNativeAppearance(id)
      presenter.finish(in: self)
    }
    highlight(0)
    let hidden = outer.allSatisfy { $0.opacity == 0 }
    highlight(0.75)
    let shown = outer.allSatisfy { $0.opacity == 0.75 }
    let clock = box.layer.animation(forKey: fadeKey) as? CABasicAnimation
    presenter.finish(in: self)
    let follows = outer.allSatisfy { l in
      let fade = l.animation(forKey: fadeKey) as? CABasicAnimation
      return fade != nil && fade?.beginTime == clock?.beginTime && fade?.duration == clock?.duration
        && (fade?.toValue as? NSNumber)?.doubleValue == 0.75
    }
    _ = presenter.release(id)
    check(
      hidden && shown && follows && outer.allSatisfy { $0.animation(forKey: fadeKey) == nil },
      "the outer shadows did not follow the highlight opacity")

    // A box that moves and grows, turns back halfway and then takes one more shadow.
    row.transitions = 4 | 8
    (row.angle, row.scale, row.scale_y) = (0, 1, 1)
    (row.translate_timing.duration, row.height_timing.duration) = (0.8, 0.8)
    func grow(_ height: CGFloat, _ x: Float) {
      row.tx = x
      s.transform = row
      presenter.sync(id, on: self)
      (box.bounds.size.height, box.center.y) = (height, height / 2)
      presenter.finish(in: self)
    }
    func copies(_ count: Int) -> Bool {
      ["transform.translation.x", "bounds.size.height", "position.y"].allSatisfy { key in
        let tracks = ([box.layer] + (shadows[id] ?? [])).map { layer -> [Double] in
          guard let track = layer.animation(forKey: "exact." + key) as? CABasicAnimation else {
            return []
          }
          return [track.beginTime, track.duration]
            + [track.fromValue, track.toValue].map { ($0 as! NSNumber).doubleValue }
        }
        return tracks.count == count + 1 && tracks.allSatisfy { !$0.isEmpty && $0 == tracks[0] }
      }
    }
    // Core Animation keeps a track on a layer in the tree until the clock of the layer ends it.
    let late = CALayer()
    for shadow in outer + [late] { layer.addSublayer(shadow) }
    func hold(_ speed: Float, _ time: Double) {
      for l in [box.layer, late] + outer { (l.speed, l.timeOffset) = (speed, time) }
      CATransaction.flush()
    }
    hold(0, 2)
    grow(80, 0)
    grow(160, 40)
    CATransaction.flush()
    let started = copies(2)
    hold(0, 2.4)
    grow(80, 0)
    let turned = copies(2)
    shadows[id] = outer + [late]
    presenter.finish(in: self)
    let joined = copies(3)
    _ = presenter.release(id)
    let left = shadows[id]!.flatMap { $0.animationKeys() ?? [] }
    check(
      started && turned && joined && left.isEmpty,
      "the outer shadows did not follow the moving box")
    hold(1, 0)
    for shadow in outer + [late] { shadow.removeFromSuperlayer() }
    shadows.removeValue(forKey: id)
    s.effects.removeValue(forKey: id)
    applyNativeAppearance(id)
    row.transitions = 1

    // An action can remove a transition on its very first movement.
    row.touch_action = 4 | 8 | 16
    s.transform = row
    presenter.sync(id, on: self)
    let gate = box.gestureRecognizers?.first as? LayoutPan
    gate?.track(.began, translation: CGPoint(x: 1, y: 0), velocity: .zero)
    check(moves == [1], "a layout pan failed to attach")
    row.transitions = 0
    s.transform = row
    presenter.sync(id, on: self)
    check(gate === box.gestureRecognizers?.first, "turning off easing retired a live pan")
    gate?.track(.changed, translation: CGPoint(x: 3, y: 0), velocity: .zero)
    check(moves == [1, 2], "turning off easing lost the current contact")
    node.generation = 2
    s.nodesMap[id] = node
    presenter.sync(id, on: self)
    let next = box.gestureRecognizers?.first as? LayoutPan
    gate?.track(.began, translation: CGPoint(x: 4, y: 0), velocity: .zero)
    check(moves == [1, 2] && gate !== next, "a recycled view retained the prior contact")
    next?.track(.began, translation: CGPoint(x: 5, y: 0), velocity: .zero)
    check(moves == [1, 2, 5], "a recycled view lost its new pan")
    let button = UIButton()
    box.addSubview(button)
    row.touch_action &= ~4
    s.transform = row
    presenter.sync(id, on: self)
    check(panEnds == ["cancel"] && next?.view == nil, "disabling a pan must cancel it once")
    check(box.gestureRecognizers?.first == nil, "a disabled pan installed a recognizer")
    check(button.superview === box && button.isUserInteractionEnabled, "the button lost its view")
    row.touch_action |= 4
    s.transform = row
    presenter.sync(id, on: self)
    next?.track(.ended, translation: .zero, velocity: .zero)
    let fresh = box.gestureRecognizers?.first as? LayoutPan
    check(fresh != nil && fresh !== next && panEnds == ["cancel"], "the old lift reached the card")
  }

  private func runHitChecks(_ report: @escaping ([String]) -> Void) {
    var failures: [String] = []
    func check(_ cond: Bool, _ msg: String) { if !cond { failures.append(msg) } }
    guard let window = self.window, let s = self.snapshot,
      let rootVC = window.rootViewController
    else {
      report(["window or root controller missing"])
      return
    }

    checkTranslation(check)
    checkParagraph(s, check)
    checkGradient(s, check)
    if fault == "baseline" {
      let rect = CGRect(x: 0, y: 0, width: 8, height: 8)
      let host = SessionView(frame: rect, identity: 1, exactApp: nil, isPrimary: true, rooted: true)
      GestureInput().checkLift(in: host, check)
      checkTransitions(s, check)
      checkPagePan(check)
    }
    checkScalePivot(s, check)
    checkScrollHits(window, s, check)

    // Case 1: Pushed UINavigationController route whose root view is SceneContent.
    let routeVC = UIViewController()
    let routeContent = SceneContent()
    routeContent.host = self
    routeContent.tag = 10
    routeContent.backgroundColor = .systemBackground
    routeVC.view = routeContent
    s.add(10, parent: -1, kind: .box, flags: 0, frame: bounds)
    let nav = UINavigationController(rootViewController: routeVC)
    rootVC.addChild(nav)
    addSubview(nav.view)
    nav.view.frame = bounds
    nav.didMove(toParent: rootVC)
    navigation[10] = nav

    let (rBtn, rField, rLink, rUnder, rHover, _, rRestored) = mountControls(
      in: routeContent, base: 10, s: s)
    window.layoutIfNeeded()

    // A navigation controller can host a floating bar beside its page.
    // Publish the whole control group once, including the close button.
    let rail = UIView()
    let editor = UISearchTextField()
    rail.addSubview(editor)
    rail.addSubview(UIButton())
    nav.view.addSubview(rail)
    func published() -> [UIView] {
      rootAccessibility { [rBtn] }.compactMap { $0 as? UIView }
    }
    let exposed = published()
    check(
      exposed.filter { $0 === rail }.count == 1, "missing native bar outside the navigation bar")
    check(
      exposed.filter { $0 === nav.navigationBar }.count == 1, "missing or repeated navigation bar")
    check(!exposed.contains { $0 === editor }, "the floating bar already publishes the editor")
    check(
      exposed.filter { $0 === rBtn }.count == 1
        && !exposed.contains { routeContent.isDescendant(of: $0) }, "a page was published twice")
    rail.accessibilityElementsHidden = true
    check(!published().contains { $0 === rail || $0 === editor }, "a hidden bar leaked")
    rail.accessibilityElementsHidden = false
    nav.view.accessibilityElementsHidden = true
    check(published() == [rBtn], "covered navigation controls remained accessible")
    nav.view.accessibilityElementsHidden = false
    let enclosing = UIView(frame: bounds)
    addSubview(enclosing)
    enclosing.addSubview(nav.view)
    enclosing.accessibilityElementsHidden = true
    check(published() == [rBtn], "controls escaped a covered ancestor")
    enclosing.accessibilityElementsHidden = false
    check(published().filter { $0 === rail }.count == 1, "uncovered bar did not return once")
    addSubview(nav.view)
    enclosing.removeFromSuperview()
    rail.removeFromSuperview()

    // Two visible columns reach the same controls through the split root.
    let split = UISplitViewController(style: .doubleColumn)
    let shared = UIView()
    let group = UIView()
    addSubview(split.view)
    split.view.addSubview(group)
    split.view.addSubview(shared)
    let rails = [UIView(), UIView()]
    for local in rails {
      let column = UINavigationController(rootViewController: UIViewController())
      split.addChild(column)
      group.addSubview(column.view)
      column.didMove(toParent: split)
      let page = column.topViewController!.view!
      if !page.isDescendant(of: column.view) { column.view.addSubview(page) }
      column.view.addSubview(local)
      columns.append(column)
    }
    let both = published()
    let count = both.filter { $0 === shared }.count
    check(count == 1, "expected one shared group, got \(count)")
    for local in rails {
      check(both.filter { $0 === local }.count == 1, "column controls missing or repeated")
    }
    columns[0].view.accessibilityElementsHidden = true
    let single = published()
    check(
      single.filter { $0 === shared }.count == 1 && !single.contains(rails[0])
        && single.contains(rails[1]), "covered column lost or repeated split controls")
    columns.removeAll()
    split.view.removeFromSuperview()

    check(
      rHover.isUserInteractionEnabled, "route setup: hover label should have interaction enabled")
    let hitRouteBtn = window.hitTest(center(of: rBtn, in: window), with: nil)
    check(
      hitRouteBtn === rBtn || hitRouteBtn?.isDescendant(of: rBtn) == true,
      "route opacity=0 SceneButton unhittable: got \(String(describing: hitRouteBtn))")
    let hitRouteField = window.hitTest(center(of: rField, in: window), with: nil)
    check(
      hitRouteField === rField || hitRouteField?.isDescendant(of: rField) == true,
      "route opacity=0 UITextField unhittable: got \(String(describing: hitRouteField))")
    let hitRouteLink = window.hitTest(center(of: rLink, in: window), with: nil)
    check(
      hitRouteLink === rLink || hitRouteLink?.isDescendant(of: rLink) == true,
      "route opacity=0 TextControl unhittable: got \(String(describing: hitRouteLink))")
    let hitRouteUnder = window.hitTest(center(of: rHover, in: window), with: nil)
    check(
      hitRouteUnder === rUnder || hitRouteUnder?.isDescendant(of: rUnder) == true,
      "route hover UILabel swallowed touch instead of hitting button behind: got \(String(describing: hitRouteUnder))"
    )
    let menuDelegate = MenuDelegate()
    let plainLabel = UILabel(frame: rUnder.frame)
    plainLabel.tag = 18
    plainLabel.text = "Plain Menu"
    s.add(
      18, parent: 10, kind: .text, flags: 0, frame: plainLabel.frame, opacity: 1, interactive: 1)
    views[18] = plainLabel
    routeContent.addSubview(plainLabel)
    let menuBox = SceneBox(frame: rUnder.frame)
    menuBox.host = self
    menuBox.tag = 19
    s.add(19, parent: 10, kind: .box, flags: 0, frame: menuBox.frame, opacity: 1, interactive: 1)
    views[19] = menuBox
    routeContent.addSubview(menuBox)
    for (kind, makeMenu): (String, () -> UIInteraction) in [
      ("edit", { UIEditMenuInteraction(delegate: nil) }),
      ("context", { UIContextMenuInteraction(delegate: menuDelegate) }),
    ] {
      for (tag, target, name, baseFlags): (UInt32, UIView, String, UInt32) in [
        (15, rHover, "hover label", SceneFlag.nativeHover),
        (18, plainLabel, "plain label", 0),
        (19, menuBox, "box", 0),
      ] {
        let isBox = target is SceneBox
        plainLabel.isHidden = target !== plainLabel
        menuBox.isHidden = target !== menuBox
        rHover.isHidden = target !== rHover
        s.nodesMap[tag]?.flags = baseFlags
        s.effects[tag]?.interactive = 1
        applyNativeAppearance(tag)
        let pt = center(of: target, in: window)
        check(
          window.hitTest(pt, with: nil) === rUnder, "\(name) blocked button before \(kind) menu")
        let menu = makeMenu()
        target.addInteraction(menu)
        applyNativeAppearance(tag)
        check(window.hitTest(pt, with: nil) === target, "\(name) with \(kind) menu lost touch hit")
        s.effects[tag]?.interactive = 0
        applyNativeAppearance(tag)
        check(
          window.hitTest(pt, with: nil) === rUnder,
          "\(name) with interactive=0 and \(kind) menu stole touch")
        s.effects[tag]?.interactive = 1
        s.nodesMap[tag]?.flags = baseFlags | SceneFlag.disabled
        applyNativeAppearance(tag)
        check(
          window.hitTest(pt, with: nil) === rUnder, "disabled \(name) with \(kind) menu stole touch"
        )
        s.nodesMap[tag]?.flags = baseFlags
        target.removeInteraction(menu)
        applyNativeAppearance(tag)
        check(
          window.hitTest(pt, with: nil) === rUnder,
          "\(name) kept stealing touch after removing \(kind) menu")
        if !isBox && baseFlags == 0 {
          check(
            !target.isUserInteractionEnabled,
            "plain label kept interaction enabled after removing \(kind) menu")
        }
      }
    }
    plainLabel.removeFromSuperview()
    menuBox.removeFromSuperview()
    rHover.isHidden = false
    withExtendedLifetime(menuDelegate) {}
    let hitRouteRestored = window.hitTest(center(of: rRestored, in: window), with: nil)
    check(
      hitRouteRestored === rRestored || hitRouteRestored?.isDescendant(of: rRestored) == true,
      "route pointer-events:auto child inside pointer-events:none parent unhittable: got \(String(describing: hitRouteRestored))"
    )

    // Case 2: Presented modal sheet whose root view is SceneContent mounted outside SessionView.
    let sheetVC = UIViewController()
    let sheetContent = SceneContent()
    sheetContent.host = self
    sheetContent.tag = 20
    sheetContent.backgroundColor = .systemBackground
    sheetVC.view = sheetContent
    let sheet = UINavigationController(rootViewController: sheetVC)
    sheet.setNavigationBarHidden(true, animated: false)
    sheet.modalPresentationStyle = .pageSheet
    modals.navigation[1] = sheet
    var entry = ExactSceneEntry()
    entry.node = 20
    entry.visit = 2
    entry.modal_group = 1
    s.mounts[20] = entry
    controllers[2] = sheetVC
    s.add(20, parent: -1, kind: .box, flags: 0, frame: bounds)
    let (sBtn, sField, sLink, sUnder, sHover, _, sRestored) = mountControls(
      in: sheetContent, base: 20, s: s)

    check(published().contains(rBtn), "an unpresented sheet hid the route")
    rootVC.present(sheet, animated: false) {
      window.layoutIfNeeded()
      check(published().isEmpty, "the sheet exposed its presenter to accessibility")
      s.mounts[20]!.order = 1 << 30
      let caption = UIAccessibilityElement(accessibilityContainer: sheetContent)
      let route = self.rootAccessibility { [rBtn, sBtn, caption] }
      check(route.contains { $0 as? UIView === rBtn }, "an undimmed sheet hid the presenter")
      check(
        !route.contains { $0 as? UIView === sBtn || $0 as? UIAccessibilityElement === caption },
        "the presenter repeated a sheet control or caption")
      sheetContent.tag = 21
      check(published().isEmpty, "a replaced sheet node exposed the route")
      sheetContent.tag = 20
      s.mounts[20]!.visit = 3
      check(published().isEmpty, "a stale sheet exposed the presenter")
      s.mounts[20]!.visit = 2
      s.mounts[20]!.order = 0
      check(published().isEmpty, "a raised sheet left the presenter accessible")
      check(!sheetContent.isDescendant(of: self), "sheet setup: expected sheet outside SessionView")
      let hitSheetBtn = window.hitTest(self.center(of: sBtn, in: window), with: nil)
      check(
        hitSheetBtn === sBtn || hitSheetBtn?.isDescendant(of: sBtn) == true,
        "sheet opacity=0 SceneButton unhittable: got \(String(describing: hitSheetBtn))")
      let hitSheetField = window.hitTest(self.center(of: sField, in: window), with: nil)
      check(
        hitSheetField === sField || hitSheetField?.isDescendant(of: sField) == true,
        "sheet opacity=0 UITextField unhittable: got \(String(describing: hitSheetField))")
      let hitSheetLink = window.hitTest(self.center(of: sLink, in: window), with: nil)
      check(
        hitSheetLink === sLink || hitSheetLink?.isDescendant(of: sLink) == true,
        "sheet opacity=0 TextControl unhittable: got \(String(describing: hitSheetLink))")
      let hitSheetUnder = window.hitTest(self.center(of: sHover, in: window), with: nil)
      check(
        hitSheetUnder === sUnder || hitSheetUnder?.isDescendant(of: sUnder) == true,
        "sheet hover UILabel swallowed touch instead of hitting button behind: got \(String(describing: hitSheetUnder))"
      )
      let hitSheetRestored = window.hitTest(self.center(of: sRestored, in: window), with: nil)
      check(
        hitSheetRestored === sRestored || hitSheetRestored?.isDescendant(of: sRestored) == true,
        "sheet pointer-events:auto child unhittable: got \(String(describing: hitSheetRestored))")
      if #available(iOS 17, *), let owner = sheetContent.window,
        let presentation = sheet.presentationController
      {
        let original = owner.overrideUserInterfaceStyle
        defer { owner.overrideUserInterfaceStyle = original }
        owner.overrideUserInterfaceStyle = .light
        owner.updateTraitsIfNeeded()
        sheetContent.updateTraitsIfNeeded()
        owner.overrideUserInterfaceStyle = .dark
        check(gradientIsDark(sheetContent), "the sheet gradient missed the pending window override")
        owner.updateTraitsIfNeeded()
        sheetContent.updateTraitsIfNeeded()
        check(
          sheetContent.traitCollection.userInterfaceStyle == .dark, "the sheet did not inherit dark"
        )
        presentation.traitOverrides.userInterfaceStyle = .light
        let dark = gradientIsDark(sheetContent)
        sheetContent.updateTraitsIfNeeded()
        check(
          dark == (sheetContent.traitCollection.userInterfaceStyle == .dark),
          "the sheet gradient disagreed with UIKit’s presentation override")
        if owner === window { check(!dark, "the window overrode the sheet gradient") }
      }
      func finish() {
        sheet.dismiss(animated: false) {
          check(published().contains(rBtn), "the dismissed sheet hid the route")
          nav.willMove(toParent: nil)
          nav.view.removeFromSuperview()
          nav.removeFromParent()
          report(failures)
        }
      }
      guard self.fault == "baseline" || self.fault == "only-top-sheet" else { return finish() }

      let page = UIViewController()
      let inner = UINavigationController(rootViewController: page)
      inner.modalPresentationStyle = .pageSheet
      let button = UIButton()
      page.view.addSubview(button)
      var innerEntry = ExactSceneEntry()
      innerEntry.node = 30
      innerEntry.visit = 3
      innerEntry.modal_group = 2
      innerEntry.order = 1 << 30
      page.view.tag = 30
      s.mounts[30] = innerEntry
      self.controllers[3] = page
      self.modals.navigation[2] = inner
      sheet.present(inner, animated: false) {
        // A live upper sheet cannot expose a route blocked by the lower sheet.
        if self.fault == "only-top-sheet" { self.modals.navigation[1] = nil }
        check(published().isEmpty, "the inner sheet bypassed the outer sheet")
        self.modals.navigation[1] = sheet
        s.mounts[20]!.order = 1 << 30
        let innerCaption = UIAccessibilityElement(accessibilityContainer: button)
        let reads = s.entryReads
        let elements = self.rootAccessibility { [rBtn, sBtn, caption, button, innerCaption] }
        check(s.entryReads == reads, "reading sheets copied the route table")
        check(
          elements.filter { $0 as? UIView === rBtn }.count == 1,
          "two undimmed sheets lost or repeated the route")
        check(
          !elements.contains {
            $0 as? UIView === sBtn || $0 as? UIView === button
              || $0 as? UIAccessibilityElement === caption
              || $0 as? UIAccessibilityElement === innerCaption
          },
          "the route repeated an element from a nested sheet")
        s.mounts[30]!.order = 0
        check(published().isEmpty, "a blocking inner sheet exposed the route")
        inner.dismiss(animated: false) {
          check(published().contains(rBtn), "the detached inner sheet still covered the route")
          finish()
        }
      }
    }
  }
}

private final class TouchEvent: UIEvent {
  override var type: UIEvent.EventType { .touches }
  var contacts: Set<UITouch>?
  override func touches(for gesture: UIGestureRecognizer) -> Set<UITouch>? { contacts }
}

private final class GuardedPage: ChainScroll {
  var coasting = false
  override var isDecelerating: Bool { coasting || super.isDecelerating }
  var vetoes = 0
  override func gestureRecognizerShouldBegin(_ gesture: UIGestureRecognizer) -> Bool {
    if gesture === panGestureRecognizer {
      vetoes += 1
      return false
    }
    return super.gestureRecognizerShouldBegin(gesture)
  }
}

private final class PanReading: UILabel, UIScrollViewDelegate {
  weak var page: UIScrollView?
  weak var inner: UIScrollView?
  var original: [UIGestureRecognizer] = []
  var contactFailure: String? = "page did not begin dragging"

  // Deliver the second contact while UIKit still tracks the first.
  func scrollViewDidScroll(_ scrollView: UIScrollView) {
    guard let inner, scrollView.isDragging, scrollView.panGestureRecognizer.view === inner,
      !original.isEmpty
    else { return }
    let before = original
    original = []
    let event = TouchEvent()
    let pan = scrollView.panGestureRecognizer
    if text == "Pinned" {
      let bounds = scrollView.bounds
      _ = scrollView.hitTest(CGPoint(x: bounds.midX, y: bounds.midY), with: event)
      contactFailure = pan.view === inner ? nil : "second finger interrupted the page drag"
    } else if text == "Short" {
      guard
        let observer = inner.gestureRecognizers?.first(where: {
          $0 !== pan && !before.contains($0)
        })
      else { return }
      let finger = UITouch()
      event.contacts = [finger, UITouch()]
      observer.touchesEnded([finger], with: event)
      contactFailure =
        observer.state == .possible && observer.numberOfTouches > 0
        ? nil : "first lift ended the shared pan"
    }
  }

  var drags = 0
  var stops = 0
  func scrollViewWillBeginDragging(_ scrollView: UIScrollView) { drags += 1 }
  func scrollViewDidEndDecelerating(_ scrollView: UIScrollView) { stops += 1 }

  override var accessibilityValue: String? {
    get {
      guard let page, let inner, page.panGestureRecognizer.view === page else { return nil }
      if let contactFailure { return contactFailure }
      if let guarded = page as? GuardedPage, guarded.vetoes != 1 { return nil }
      return
        "\(Int(page.contentOffset.y.rounded())),\(Int(inner.contentOffset.y.rounded())),\(drags),\(stops)"
    }
    set {}
  }
}

extension SessionView {
  private func mountPanRow(_ row: SceneBox, width: UIUserInterfaceSizeClass) -> UIViewController {
    let root = window!.rootViewController!
    let child = UIViewController()
    root.addChild(child)
    child.view = row
    root.setOverrideTraitCollection(UITraitCollection(horizontalSizeClass: width), forChild: child)
    addSubview(row)
    child.didMove(toParent: root)
    return child
  }

  private func checkPagePan(_ check: (Bool, String) -> Void) {
    let row = SceneBox(frame: CGRect(x: 0, y: 0, width: 360, height: 120))
    let child = mountPanRow(row, width: .regular)
    defer {
      child.willMove(toParent: nil)
      row.removeFromSuperview()
      child.removeFromParent()
    }
    let page = GuardedPage(frame: row.bounds)
    page.contentSize = CGSize(width: 360, height: 420)
    let side = SceneScroll(frame: CGRect(x: 0, y: 0, width: 80, height: 120))
    let button = UIButton(frame: side.bounds)
    side.addSubview(button)
    row.addSubview(page)
    row.addSubview(side)
    let event = TouchEvent()
    let pan = page.panGestureRecognizer
    func hit() {
      check(side.hitTest(CGPoint(x: 20, y: 40), with: event) === button, "sidebar lost its button")
    }
    let original = side.gestureRecognizers ?? []
    hit()
    check(pan.view === side, "sidebar missed the pan")
    _ = page.hitTest(CGPoint(x: 250, y: 40), with: event)
    check(pan.view === page, "direct hit lost its pan")
    hit()
    let observer = side.gestureRecognizers?.first { $0 !== pan && !original.contains($0) }
    observer?.touchesCancelled([], with: event)
    check(pan.view === page, "cancelled touch kept the pan")
    page.coasting = true
    hit()
    check(pan.view === page, "sidebar took a coasting pan")
    page.coasting = false
    for scroll in [side as UIScrollView, page] {
      hit()
      check(pan.view === side, "sidebar missed a fresh touch")
      resetPagePan(scroll)
      check(pan.view === page, "recycled view kept a pan")
    }
    hit()
    let other = SceneScroll(frame: row.bounds)
    other.contentSize = page.contentSize
    row.insertSubview(other, at: 0)
    hit()
    check(pan.view === side && other.panGestureRecognizer.view === other, "sidebar took two pans")
  }

  private func mountPans() {
    let names = [
      "Nested", "Pinned", "Short", "Refresh", "Right", "Compact", "Guarded", "Independent",
    ]
    let height = floor(bounds.height / CGFloat(names.count))
    for (index, name) in names.enumerated() {
      let row = SceneBox(
        frame: CGRect(x: 0, y: CGFloat(index) * height, width: bounds.width, height: height))
      _ = mountPanRow(row, width: name == "Compact" ? .compact : .regular)
      let page: ChainScroll =
        name == "Guarded" ? GuardedPage(frame: row.bounds) : SceneScroll(frame: row.bounds)
      let inner = SceneScroll(
        frame: CGRect(x: 0, y: 0, width: row.bounds.width / 4, height: height))
      for scroll in [page, inner] {
        (scroll as? SceneScroll)?.host = self
        scroll.contentInsetAdjustmentBehavior = .never
        scroll.backgroundColor = scroll === page ? .systemGray : .systemBlue
        scroll.contentSize = CGSize(width: scroll.bounds.width, height: height + 200)
      }
      row.addSubview(page)
      row.addSubview(inner)
      switch name {
      case "Nested":
        page.addSubview(inner)
        page.contentOffset.y = 80
        inner.frame.origin.y = 80
        inner.contentInset.top = 12
        inner.contentOffset.y = -12
      case "Pinned":
        inner.contentInset.bottom = 12
        inner.contentOffset.y = 212
      case "Short":
        inner.contentSize.height = height
        page.frame = row.bounds.divided(atDistance: inner.bounds.width, from: .minXEdge).remainder
        page.contentSize.width = page.bounds.width
        let button = UIButton(type: .system)
        button.frame = inner.bounds
        button.setTitle("Choose", for: .normal)
        button.addAction(
          UIAction { [weak button] _ in button?.setTitle("Chosen", for: .normal) },
          for: .touchUpInside)
        inner.addSubview(button)
      case "Right":
        inner.frame.origin.x = row.bounds.maxX - inner.bounds.width
        inner.contentInset.top = 12
        inner.contentOffset.y = -12
        page.frame.size.width = inner.frame.minX - 1 / traitCollection.displayScale
        page.contentSize.width = page.bounds.width
        page.contentOffset.y = 120
      case "Compact", "Guarded":
        inner.contentOffset.y = 200
      case "Refresh":
        page.contentOffset.y = 80
        let refresh = UIRefreshControl()
        refresh.addAction(
          UIAction { [weak refresh] _ in refresh?.endRefreshing() }, for: .valueChanged)
        inner.refreshControl = refresh
      default:
        inner.frame.origin.x = 24
        inner.contentOffset.y = 200
      }
      if name == "Pinned" || name == "Refresh" {
        inner.addSubview(SceneButtonBase(frame: CGRect(origin: .zero, size: inner.contentSize)))
      }
      let reading = PanReading(frame: row.bounds)
      if name == "Pinned" || name == "Short" {
        reading.original = inner.gestureRecognizers ?? []
      } else {
        reading.contactFailure = nil
      }
      reading.page = page
      reading.inner = inner
      page.delegate = reading
      reading.textAlignment = .center
      reading.text = name
      row.addSubview(reading)
    }
  }
}
