const COLOUR_SCOPE_HOST: &str = r#"
struct Revision {
  struct Header { var whole: UInt8 = 0 }
  struct Replace { var from: UInt32 = 0; var node: UInt32 = 0 }
  struct Removal { var table: UInt32 = 0; var key: UInt64 = 0 }
  var header = Header()
  var replaces: [Replace] = []
  var nodes: [ExactSceneNode] = []
  var children: UnsafeBufferPointer<UInt32> = UnsafeBufferPointer(start: nil, count: 0)
  var scopes: [ExactSceneColourScope] = []
  var removals: [Removal] = []
}
extension Snapshot {
  func subtree(_ roots: [UInt32]) -> [UInt32] {
    var out: [UInt32] = []
    var stack = Array(roots.reversed())
    while let id = stack.popLast() {
      out.append(id)
      stack.append(contentsOf: children(id).reversed())
    }
    return out
  }
}
@MainActor func refreshBarSchemes(_ host: SessionView, _ changed: Set<UInt32>) {
  host.barChanges = changed
}
@MainActor func paintGroupedLines(_ host: SessionView, _ id: UInt32) {
  guard let sep = host.groupedSeparators[id], let view = host.views[id] else { return }
  sep.fillColor = UIColor.separator.resolvedColor(with: view.traitCollection).cgColor
}
@MainActor var cardFill: UIColor?
@MainActor func groupedColours(_: SessionView, _: UInt32, _: ExactScenePaint) -> (UIColor?, UIColor?) {
  (cardFill, nil)
}
@MainActor func resetRecycledMotion(_ host: SessionView, _ id: UInt32, _ view: UIView) {
  // Mirrors MotionHost.resetRecycled(id, view:on:) clearing layer.backgroundColor.
  view.layer.backgroundColor = nil
}
@MainActor func refreshGradient(_ view: some UIView) {}
@MainActor func routeScopeRoot(_ host: SessionView, _ visit: UInt32) -> UIView? { nil }
extension SessionView {
  var entryByNode: [UInt32: (node: UInt32, visit: UInt32)] { [:] }
  var groupedSeparators: [UInt32: CAShapeLayer] {
    get { (objc_getAssociatedObject(self, Self.sepKey) as? [UInt32: CAShapeLayer]) ?? [:] }
    set { objc_setAssociatedObject(self, Self.sepKey, newValue, .OBJC_ASSOCIATION_RETAIN_NONATOMIC) }
  }
  private static let sepKey = unsafeBitCast(CAShapeLayer.self, to: UnsafeRawPointer.self)
  var containerAccess: Set<ObjectIdentifier> {
    get { [] }
    set {}
  }
  func packedControlColour(_ light: UInt32, _ dark: UInt32) -> UIColor { dynamicColor(light, dark) }
  func updateViewportGround() { viewportGroundUpdates += 1 }
  func isPoolableView(_ vt: UIView.Type) -> Bool { vt == SceneBox.self }
  func canPoolLayer(_ layer: CALayer) -> Bool { true }
  func viewShapeFlags() -> UInt32 { 0 }
  func resetRecycledAccess(_ id: UInt32, _ view: UIView) {}
  func resetRecycledHover(_ view: UIView) {}
  func resetRecycledGesture(_ view: UIView) {}
  func resetRecycledGlyphText(_ view: UIView) {}
  func resetRecycledImage(_ id: UInt32, _ view: UIView, next: UInt32) {}
  func resetRecycledScroll(_ id: UInt32, _ view: UIView) {}
  func resetRecycledButton(_ view: UIView) {}
  func resetRecycledVector(_ id: UInt32, _ view: UIView) {}
  func resetRecycledInput(_ id: UInt32, _ view: UIView) {}
  func detachRecycledLayer(_ id: UInt32) -> CALayer? { nil }
  func adoptRecycledLayer(_ id: UInt32, _ layer: CALayer) {}
  func adoptRecycledTestIdentifier(_ id: UInt32, _ view: UIView) {}
  func worked(_ name: String, _ id: UInt32) {}
}

"#;

#[test]
fn inherited_caret_colour_clears_and_follows_recycled_fields() {
    let tmp = tempfile::tempdir().unwrap();
    let harness = tmp.path().join("Harness.swift");
    let bin = tmp.path().join("caret");
    fs::write(
        &harness,
        [
            BOX_HOST,
            COLOUR_SCOPE_HOST,
            include_str!("CaretProbe.swift"),
        ]
        .concat(),
    )
    .unwrap();
    compile_scene_with_defines(
        &[
            &root().join("apple/swift/Style.swift"),
            &root().join("apple/swift/ColourScopes.swift"),
            &root().join("apple/swift/RowRecycle.swift"),
            &root().join("apple/accent/CaretColour.swift"),
            &harness,
        ],
        &bin,
        true,
        true,
        &["COLOUR_SCOPES"],
    );
    let run = Command::new(&bin).output().unwrap();
    assert!(
        run.status.success(),
        "{}",
        String::from_utf8_lossy(&run.stderr)
    );
}

// LLP 1172.020 E3: an alert takes its tint from the window, which holds the built accent.
#[test]
#[ignore = "compiles the colour scopes and tints a window on an iOS Simulator"]
fn the_window_takes_the_accent_of_the_root_only_where_it_follows_a_dial() {
    let tmp = tempfile::tempdir().unwrap();
    let harness = tmp.path().join("Harness.swift");
    let bin = tmp.path().join("window");
    let probe = include_str!("WindowAccentProbe.swift");
    fs::write(&harness, [BOX_HOST, COLOUR_SCOPE_HOST, probe].concat()).unwrap();
    compile_scene_with_defines(
        &[
            &root().join("apple/swift/Style.swift"),
            &root().join("apple/swift/ColourScopes.swift"),
            &root().join("apple/swift/RowRecycle.swift"),
            &root().join("apple/accent/WindowAccent.swift"),
            &harness,
        ],
        &bin,
        false,
        true,
        &["COLOUR_SCOPES"],
    );
    let sim = Simulator::named("window-accent").unwrap();
    let key = "<key>ExactAccentFollowsDial</key><true/>";
    for (key, mode) in [("", "fixed"), (key, "follows")] {
        let plist = format!("<plist version=\"1.0\"><dict>{key}</dict></plist>");
        fs::write(tmp.path().join("Info.plist"), plist).unwrap();
        simctl(&["spawn", &sim.id, bin.to_str().unwrap(), mode]).unwrap();
    }
}

const DYNAMIC_DIRECT_HARNESS: &str = r#"
@main
@MainActor
struct DynamicDirectMain {
  static let lightBytes = [255, 255, 255, 255]
  static let darkBytes = [28, 28, 30, 255]

  static func check(_ cond: Bool, _ msg: String) {
    if !cond {
      fputs("FAIL: \(msg)\n", stderr)
      exit(2)
    }
  }

  static func bytes(_ color: CGColor?) -> [Int] {
    guard let color else { return [] }
    var (r, g, b, a) = (CGFloat(0), CGFloat(0), CGFloat(0), CGFloat(0))
    guard UIColor(cgColor: color).getRed(&r, green: &g, blue: &b, alpha: &a) else { return [] }
    return [r, g, b, a].map { Int(($0 * 255).rounded()) }
  }

  static func refresh(_ view: UIView) {
    if #available(iOS 17, *) { view.updateTraitsIfNeeded() }
  }

  static func main() {
    let window = UIWindow(frame: CGRect(x: 0, y: 0, width: 320, height: 480))
    window.overrideUserInterfaceStyle = .dark
    refresh(window)
    let host = SessionView(frame: window.bounds)
    window.addSubview(host)
    let s = host.snapshot!

    var card = ExactScenePaint()
    card.background_light = 0xffffffff
    card.background_dark = 0x1c1c1eff
    card.top_left_x = 18; card.top_left_y = 18
    card.top_right_x = 18; card.top_right_y = 18
    card.bottom_right_x = 18; card.bottom_right_y = 18
    card.bottom_left_x = 18; card.bottom_left_y = 18

    // 1. Dynamic SceneBox styled while detached resolves via UIKit upon mount into a dark window
    //    and keeps its rounded fill on view.layer with no sibling ScopedPaintLayer.
    let box = SceneBox(frame: CGRect(x: 0, y: 0, width: 200, height: 120))
    box.host = host
    box.tag = 1
    host.views[1] = box
    var node = ExactSceneNode()
    node.node = 1; node.width = 200; node.height = 120
    s.nodes[1] = node
    s.paints[1] = card
    host.style(1)

    check(
      host.layers[1] == nil,
      "dynamic borderless SceneBox must not allocate a sibling ScopedPaintLayer"
    )
    check(box.backgroundColor != nil, "dynamic SceneBox must install UIView.backgroundColor")
    check(
      box.layer.cornerRadius == 18 && box.layer.cornerCurve == .circular,
      "dynamic SceneBox must keep cornerRadius=18 directly on view.layer; got \(box.layer.cornerRadius)"
    )

    // 2. FitSheet assigns the dynamic UIColor itself when opaque in both schemes so the sheet
    //    ground tracks later appearance flips automatically without re-running applyFitSheetGround,
    //    and falls back to resolved color when opaque in only one scheme.
    let sheetContent = UIView(frame: CGRect(x: 0, y: 0, width: 200, height: 240))
    window.addSubview(sheetContent)
    sheetContent.overrideUserInterfaceStyle = .light
    refresh(sheetContent)
    var flatCard = card
    flatCard.top_left_x = 0; flatCard.top_left_y = 0
    flatCard.top_right_x = 0; flatCard.top_right_y = 0
    flatCard.bottom_right_x = 0; flatCard.bottom_right_y = 0
    flatCard.bottom_left_x = 0; flatCard.bottom_left_y = 0
    s.paints[1] = flatCard
    host.style(1)
    applyFitSheetGround(sheetContent, CGRect(x: 0, y: 0, width: 200, height: 120), box.layer)
    check(
      bytes(sheetContent.layer.backgroundColor) == lightBytes,
      "FitSheet must start in light sheet traits; got \(bytes(sheetContent.layer.backgroundColor))"
    )
    sheetContent.overrideUserInterfaceStyle = .dark
    refresh(sheetContent)
    check(
      bytes(sheetContent.layer.backgroundColor) == darkBytes,
      "FitSheet dynamic ground must track dark flip without restyle; got \(bytes(sheetContent.layer.backgroundColor))"
    )
    var halfOpaque = flatCard
    halfOpaque.background_dark = 0x1c1c1e80
    s.paints[1] = halfOpaque
    host.style(1)
    sheetContent.backgroundColor = .clear
    applyFitSheetGround(sheetContent, CGRect(x: 0, y: 0, width: 200, height: 120), box.layer)
    check(
      sheetContent.backgroundColor == .clear,
      "FitSheet must preserve clear material when dark fill is translucent"
    )
    // A route root pinned dark via overrideUserInterfaceStyle keeps dark ground on a light sheet,
    // even while detached from a window.
    s.paints[1] = flatCard
    host.style(1)
    box.overrideUserInterfaceStyle = .dark
    sheetContent.overrideUserInterfaceStyle = .light
    refresh(sheetContent)
    applyFitSheetGround(sheetContent, CGRect(x: 0, y: 0, width: 200, height: 120), box.layer)
    check(
      bytes(sheetContent.layer.backgroundColor) == darkBytes,
      "FitSheet must honor route overrideUserInterfaceStyle while detached; got \(bytes(sheetContent.layer.backgroundColor))"
    )
    box.overrideUserInterfaceStyle = .unspecified
    sheetContent.removeFromSuperview()
    s.paints[1] = card
    host.style(1)

    host.addSubview(box)
    check(
      bytes(box.layer.backgroundColor) == darkBytes,
      "mounting dynamic SceneBox into dark window must resolve dark fill; got \(bytes(box.layer.backgroundColor))"
    )

    // 3. Moving between light/dark color scopes and overriding directly updates automatically,
    //    and real ColourScopes.swift SceneBox.refreshScopedPaint recolors grouped separators.
    let separator = CAShapeLayer()
    host.groupedSeparators[1] = separator
    let lightSep = bytes(UIColor.separator.resolvedColor(with: UITraitCollection(userInterfaceStyle: .light)).cgColor)
    let darkSep = bytes(UIColor.separator.resolvedColor(with: UITraitCollection(userInterfaceStyle: .dark)).cgColor)
    let scope = UIView(frame: host.bounds)
    scope.overrideUserInterfaceStyle = .light
    host.addSubview(scope)
    refresh(scope)
    scope.addSubview(box)
    check(
      bytes(box.layer.backgroundColor) == lightBytes,
      "moving dynamic SceneBox into light scope must resolve light fill; got \(bytes(box.layer.backgroundColor))"
    )
    check(
      bytes(separator.fillColor) == lightSep,
      "grouped separator must recolor to light on scope change; got \(bytes(separator.fillColor))"
    )
    scope.overrideUserInterfaceStyle = .dark
    refresh(scope)
    check(
      bytes(box.layer.backgroundColor) == darkBytes,
      "flipping scope to dark must resolve dark fill; got \(bytes(box.layer.backgroundColor))"
    )
    check(
      bytes(separator.fillColor) == darkSep,
      "grouped separator must recolor to dark on scope flip; got \(bytes(separator.fillColor))"
    )
    scope.overrideUserInterfaceStyle = .unspecified
    window.overrideUserInterfaceStyle = .light
    refresh(window)
    window.layoutIfNeeded()
    check(
      bytes(box.layer.backgroundColor) == lightBytes,
      "inheriting light window must resolve light fill; got \(bytes(box.layer.backgroundColor))"
    )
    box.overrideUserInterfaceStyle = .dark
    refresh(box)
    check(
      bytes(box.layer.backgroundColor) == darkBytes,
      "direct box dark override must resolve dark fill; got \(bytes(box.layer.backgroundColor))"
    )
    box.overrideUserInterfaceStyle = .unspecified
    refresh(box)

    // 3b. presentColourScopes refreshes direct-painted SceneBox roots (separator + viewport ground).
    host.mountedRoots = [1]
    var darkScope = ExactSceneColourScope()
    darkScope.node = 1
    darkScope.scheme = SceneScopeScheme.dark.rawValue
    darkScope.accent = SceneScopeAccent.inherit.rawValue
    s.scopes[1] = darkScope
    var scopeRev = Revision()
    scopeRev.scopes = [darkScope]
    let groundBefore = host.viewportGroundUpdates
    host.presentColourScopes(scopeRev, mounted: [])
    check(
      bytes(box.layer.backgroundColor) == darkBytes,
      "presentColourScopes must resolve direct SceneBox dark fill; got \(bytes(box.layer.backgroundColor))"
    )
    check(
      bytes(separator.fillColor) == darkSep,
      "presentColourScopes must recolor direct SceneBox separator; got \(bytes(separator.fillColor))"
    )
    check(
      host.viewportGroundUpdates == groundBefore + 1,
      "presentColourScopes must update viewport ground for direct root SceneBox; got \(host.viewportGroundUpdates - groundBefore)"
    )
    s.scopes[1] = nil
    var clearScopeRev = Revision()
    clearScopeRev.removals = [
      Revision.Removal(table: SceneTable.colourscope.rawValue, key: 1)
    ]
    host.presentColourScopes(clearScopeRev, mounted: [])
    check(
      bytes(box.layer.backgroundColor) == lightBytes,
      "removing scope via presentColourScopes must restore light fill; got \(bytes(box.layer.backgroundColor))"
    )
    host.mountedRoots = []

    host.installedColourScopes.insert(7)
    var removal = Revision()
    removal.removals = [7, 8].map { Revision.Removal(table: SceneTable.node.rawValue, key: $0) }
    host.presentColourScopes(removal, mounted: [])
    check(host.barChanges == [7], "only removed nodes with scopes should refresh bars")

    // 4. In-place row recycling with MotionHost clearing layer.backgroundColor must still restore
    //    the new row's identical dynamic fill when style(new) runs.
    var node3 = ExactSceneNode()
    node3.node = 3; node3.width = 200; node3.height = 120
    s.nodes[3] = node3
    s.paints[3] = card
    let detached = host.detachRecycledViews([(old: 1, new: 3)])
    host.adoptRecycledViews(detached)
    host.style(3)
    check(
      bytes(box.layer.backgroundColor) == lightBytes,
      "in-place recycled dynamic SceneBox after MotionHost reset must restore fill; got \(bytes(box.layer.backgroundColor))"
    )
    // Restore node 1 mapping for the remaining checks.
    let restore = host.detachRecycledViews([(old: 3, new: 1)])
    host.adoptRecycledViews(restore)
    host.style(1)

    // 4b. The card of a grouped list has a system colour, which UIView does not always give up.
    cardFill = .secondarySystemGroupedBackground
    host.style(1)
    let lent = host.detachRecycledViews([(old: 1, new: 3)])
    check(box.backgroundColor == nil, "a recycled box kept its system colour")
    host.adoptRecycledViews(lent)
    host.style(3)
    check(box.layer.backgroundColor != nil, "a recycled card stayed empty")
    host.adoptRecycledViews(host.detachRecycledViews([(old: 3, new: 1)]))
    cardFill = nil
    host.style(1)

    // 5. Transitioning to a bordered paint clears view.backgroundColor so dark flips never resurrect it.
    var bordered = card
    bordered.top = 1; bordered.right = 1; bordered.bottom = 1; bordered.left = 1
    bordered.top_light = 0x112233ff; bordered.top_dark = 0x445566ff
    bordered.right_light = 0x112233ff; bordered.right_dark = 0x445566ff
    bordered.bottom_light = 0x112233ff; bordered.bottom_dark = 0x445566ff
    bordered.left_light = 0x112233ff; bordered.left_dark = 0x445566ff
    s.paints[1] = bordered
    host.style(1)
    check(host.layers[1] != nil, "bordered SceneBox must use ScopedPaintLayer")
    check(box.backgroundColor == nil && box.layer.backgroundColor == nil, "bordered SceneBox must clear view.backgroundColor")
    window.overrideUserInterfaceStyle = .dark
    refresh(window)
    window.layoutIfNeeded()
    check(box.layer.backgroundColor == nil, "dark flip must not resurrect cleared SceneBox backgroundColor")

    // 6. Pooling a dynamic SceneBox clears view.backgroundColor so reuse never resurrects old color.
    s.paints[1] = card
    host.style(1)
    check(box.backgroundColor != nil, "restored dynamic SceneBox must set view.backgroundColor")
    let pooled = host.poolRemovedView(1, box)
    check(pooled, "SceneBox must enter recycle pool")
    host.addSubview(box)
    window.overrideUserInterfaceStyle = .light
    refresh(window)
    window.overrideUserInterfaceStyle = .dark
    refresh(window)
    window.layoutIfNeeded()
    check(
      box.layer.backgroundColor == nil,
      "pooled SceneBox must not resurrect dynamic background on trait change; got \(bytes(box.layer.backgroundColor))"
    )

    // 7. Dynamic UILabel under COLOUR_SCOPES stays on ScopedPaintLayer so layer.backgroundColor stays non-nil.
    let label = UILabel(frame: CGRect(x: 0, y: 140, width: 120, height: 24))
    label.tag = 2
    host.views[2] = label
    host.addSubview(label)
    var labelNode = ExactSceneNode()
    labelNode.node = 2; labelNode.y = 140; labelNode.width = 120; labelNode.height = 24
    s.nodes[2] = labelNode
    s.paints[2] = card
    host.style(2)
    check(host.layers[2] != nil, "dynamic UILabel under COLOUR_SCOPES must keep ScopedPaintLayer")
    check(bytes(host.layers[2]?.backgroundColor) == darkBytes, "dynamic UILabel layer must resolve dark fill")

    // A grouped sheet links colour scopes even when no scope is installed.
    // New controls are styled before insertion into the app's overridden window.
    for (id, control): (UInt32, UIControl) in [(4, SceneControl()), (5, UITextField())] {
      let dark = control.traitCollection.userInterfaceStyle != .dark
      window.overrideUserInterfaceStyle = dark ? .dark : .light
      refresh(window)
      control.tag = Int(id)
      host.views[id] = control
      node.node = id
      s.nodes[id] = node
      s.paints[id] = card
      host.style(id)
      host.addSubview(control)
      refresh(control)
      let layer = host.layers[id]
      check(
        bytes(layer?.backgroundColor) == (dark ? darkBytes : lightBytes),
        "\(type(of: control)) kept the device fill after mounting"
      )

      scope.overrideUserInterfaceStyle = dark ? .light : .dark
      refresh(scope)
      scope.addSubview(control)
      host.style(id)
      check(
        bytes(layer?.backgroundColor) == (dark ? lightBytes : darkBytes),
        "\(type(of: control)) ignored its local appearance"
      )
    }

    print("DYNAMIC_DIRECT_SCENE_BOX_PASSED")
    exit(0)
  }
}
"#;

#[test]
#[ignore = "runs production Style, ColourScopes, FitSheet, and RowRecycle under COLOUR_SCOPES on iOS simulator"]
fn dynamic_scene_box_paints_directly_under_colour_scopes_with_w1_seeds() {
    let style_src = fs::read_to_string(root().join("apple/swift/Style.swift")).unwrap();
    let scopes_src = fs::read_to_string(root().join("apple/swift/ColourScopes.swift")).unwrap();
    let recycle_src = fs::read_to_string(root().join("apple/swift/RowRecycle.swift")).unwrap();
    let fit_sheet = root().join("apple/swift/FitSheet.swift");
    let tmp = tempfile::tempdir().unwrap();
    let style_path = tmp.path().join("Style.swift");
    let scopes_path = tmp.path().join("ColourScopes.swift");
    let recycle_path = tmp.path().join("RowRecycle.swift");
    let harness_path = tmp.path().join("Harness.swift");
    let bin = tmp.path().join("dynamic_direct");
    let defines = ["COLOUR_SCOPES"];

    fs::write(&style_path, &style_src).unwrap();
    fs::write(&scopes_path, &scopes_src).unwrap();
    fs::write(&recycle_path, &recycle_src).unwrap();
    fs::write(
        &harness_path,
        [BOX_HOST, COLOUR_SCOPE_HOST, DYNAMIC_DIRECT_HARNESS].concat(),
    )
    .unwrap();
    compile_scene_with_defines(
        &[
            &style_path,
            &scopes_path,
            &recycle_path,
            &fit_sheet,
            &harness_path,
        ],
        &bin,
        false,
        true,
        &defines,
    );

    // W1 seed 1: revert SceneBox dynamic direct paint back to sibling ScopedPaintLayer.
    let seeded_style = style_src.replacen(
        "let solidDirect = p.background_light == p.background_dark || views[id] is SceneBox",
        "let solidDirect = p.background_light == p.background_dark",
        1,
    );
    assert_ne!(
        seeded_style, style_src,
        "W1 dynamic SceneBox solidDirect anchor must exist"
    );
    let seeded_style_path = tmp.path().join("StyleSeed.swift");
    let seeded_style_bin = tmp.path().join("dynamic_direct_style_seed");
    fs::write(&seeded_style_path, &seeded_style).unwrap();
    compile_scene_with_defines(
        &[
            &seeded_style_path,
            &scopes_path,
            &recycle_path,
            &fit_sheet,
            &harness_path,
        ],
        &seeded_style_bin,
        false,
        true,
        &defines,
    );

    // W1 seed 2: skip clearing view.backgroundColor in resetRecycledCommon (B1 + pooled resurrection).
    let seeded_recycle = recycle_src.replacen(
        "    if view.backgroundColor != nil { view.backgroundColor = nil }\n",
        "",
        1,
    );
    assert_ne!(
        seeded_recycle, recycle_src,
        "W1 RowRecycle view.backgroundColor clear anchor must exist"
    );
    let seeded_recycle_path = tmp.path().join("RowRecycleSeed.swift");
    let seeded_recycle_bin = tmp.path().join("dynamic_direct_recycle_seed");
    fs::write(&seeded_recycle_path, &seeded_recycle).unwrap();
    compile_scene_with_defines(
        &[
            &style_path,
            &scopes_path,
            &seeded_recycle_path,
            &fit_sheet,
            &harness_path,
        ],
        &seeded_recycle_bin,
        false,
        true,
        &defines,
    );

    // W1 seed 3: freeze FitSheet ground to resolved CGColor instead of returning dynamic UIColor (B2).
    let seeded_ground = style_src.replacen(
        "if light.alpha == 1 && dark.alpha == 1 { return bg }",
        "if false && light.alpha == 1 && dark.alpha == 1 { return bg }",
        1,
    );
    assert_ne!(
        seeded_ground, style_src,
        "W1 opaqueGroundColor dynamic anchor must exist"
    );
    let seeded_ground_path = tmp.path().join("StyleGroundSeed.swift");
    let seeded_ground_bin = tmp.path().join("dynamic_direct_ground_seed");
    fs::write(&seeded_ground_path, &seeded_ground).unwrap();
    compile_scene_with_defines(
        &[
            &seeded_ground_path,
            &scopes_path,
            &recycle_path,
            &fit_sheet,
            &harness_path,
        ],
        &seeded_ground_bin,
        false,
        true,
        &defines,
    );

    // W1 seed 4: skip paintGroupedLines in refreshDirectPaint (B3).
    let seeded_grouped = style_src.replacen("    paintGroupedLines(self, id)\n", "", 1);
    assert_ne!(
        seeded_grouped, style_src,
        "W1 refreshDirectPaint grouped-lines anchor must exist"
    );
    let seeded_grouped_path = tmp.path().join("StyleGroupedSeed.swift");
    let seeded_grouped_bin = tmp.path().join("dynamic_direct_grouped_seed");
    fs::write(&seeded_grouped_path, &seeded_grouped).unwrap();
    compile_scene_with_defines(
        &[
            &seeded_grouped_path,
            &scopes_path,
            &recycle_path,
            &fit_sheet,
            &harness_path,
        ],
        &seeded_grouped_bin,
        false,
        true,
        &defines,
    );

    // W1 seed 5: skip direct-box refresh branch inside ColourScopes.presentColourScopes.
    let seeded_scopes = scopes_src.replacen(
        "if let box = views[id] as? SceneBox, layers[id] == nil {",
        "if false, let box = views[id] as? SceneBox, layers[id] == nil {",
        1,
    );
    assert_ne!(
        seeded_scopes, scopes_src,
        "W1 presentColourScopes direct SceneBox anchor must exist"
    );
    let seeded_scopes_path = tmp.path().join("ColourScopesSeed.swift");
    let seeded_scopes_bin = tmp.path().join("dynamic_direct_scopes_seed");
    fs::write(&seeded_scopes_path, &seeded_scopes).unwrap();
    compile_scene_with_defines(
        &[
            &style_path,
            &seeded_scopes_path,
            &recycle_path,
            &fit_sheet,
            &harness_path,
        ],
        &seeded_scopes_bin,
        false,
        true,
        &defines,
    );

    let sim = Simulator::named("dynamic-direct-box").expect("pinned simulator");
    let run = |path: &Path| simctl(&["spawn", &sim.id, path.to_str().unwrap()]);
    let stdout = run(&bin).expect("dynamic SceneBox must paint directly under COLOUR_SCOPES");
    assert!(
        stdout.contains("DYNAMIC_DIRECT_SCENE_BOX_PASSED"),
        "missing pass marker in {stdout}"
    );
    let style_failure = run(&seeded_style_bin)
        .expect_err("reverting solidDirect must fail on sibling ScopedPaintLayer")
        .to_string();
    assert!(
        style_failure.contains("exit status: 2")
            && style_failure.contains(
                "dynamic borderless SceneBox must not allocate a sibling ScopedPaintLayer"
            ),
        "unexpected failure in seeded Style.swift: {style_failure}"
    );
    let recycle_failure = run(&seeded_recycle_bin)
        .expect_err("omitting view.backgroundColor clear in RowRecycle must lose in-place fill")
        .to_string();
    assert!(
        recycle_failure.contains("exit status: 2")
            && recycle_failure.contains(
                "in-place recycled dynamic SceneBox after MotionHost reset must restore fill"
            ),
        "unexpected failure in seeded RowRecycle.swift: {recycle_failure}"
    );
    let ground_failure = run(&seeded_ground_bin)
        .expect_err("freezing FitSheet ground to CGColor must miss dark flip")
        .to_string();
    assert!(
        ground_failure.contains("exit status: 2")
            && ground_failure
                .contains("FitSheet dynamic ground must track dark flip without restyle"),
        "unexpected failure in seeded opaqueGroundColor: {ground_failure}"
    );
    let grouped_failure = run(&seeded_grouped_bin)
        .expect_err("omitting paintGroupedLines in refreshDirectPaint must keep stale separator")
        .to_string();
    assert!(
        grouped_failure.contains("exit status: 2")
            && grouped_failure.contains("grouped separator must recolor to light on scope change"),
        "unexpected failure in seeded refreshDirectPaint: {grouped_failure}"
    );
    let scopes_failure = run(&seeded_scopes_bin)
        .expect_err("skipping direct-box branch in presentColourScopes must miss viewport ground")
        .to_string();
    assert!(
        scopes_failure.contains("exit status: 2")
            && scopes_failure.contains(
                "presentColourScopes must update viewport ground for direct root SceneBox"
            ),
        "unexpected failure in seeded ColourScopes.swift: {scopes_failure}"
    );
}

#[test]
#[ignore = "runs the UIKit paint and row reuse paths on the simulator"]
fn extended_box_keeps_its_paint_children_and_clip_together() {
    let tmp = tempfile::tempdir().unwrap();
    let harness = tmp.path().join("Harness.swift");
    let bin = tmp.path().join("chart");
    let chart = r#"
final class Field: UIView {
  override var canBecomeFirstResponder: Bool { true }
}
@main @MainActor
struct Chart {
  static func main() {
    guard #available(iOS 26, *) else { return }
    let window = UIWindow(frame: UIScreen.main.bounds)
    let owner = UIViewController()
    let host = SessionView(frame: window.bounds)
    owner.view = host
    window.rootViewController = owner
    window.isHidden = false
    defer { window.isHidden = true }
    let scene = host.snapshot!
    var node = ExactSceneNode()
    node.node = 7
    node.width = 150
    node.height = 40
    scene.nodes[7] = node
    let box = SceneBox(frame: .zero)
    box.tag = 7
    host.views[7] = box
    host.addSubview(box)
    let bar = UIButton(frame: box.bounds)
    box.addSubview(bar)
    applyBoxEdges(box, 10)
    let content = boxEdgeContent(box)
    var failures: [String] = []
    func check(_ ok: Bool, _ name: String) {
      if !ok { failures.append(name) }
    }
    check(content !== box && content.subviews == [bar], "existing bar")
    bar.removeFromSuperview()
    let target = boxEdgeContent(box)
    check(target.tag == 7, "parent id for child ordering")
    var clip = ExactSceneClipRect()
    clip.width = node.width
    clip.height = node.height
    scene.clips[7] = clip
    var gradient = ExactSceneLinearGradient()
    gradient.node = 7
    scene.gradient = gradient
    host.style(7)
    check(!box.layer.masksToBounds && box.layer.mask == nil && target.layer.masksToBounds, "clip")
    // A new box receives its style before the first frame.
    box.frame = node.frame
    refreshGradient(box as UIView)
    window.layoutIfNeeded()
    let fill = NativeGradient.current(box)?.layer
    check(fill?.superlayer === target.superview?.layer && fill?.frame == box.bounds, "gradient")
    var paint = ExactScenePaint()
    paint.top = 2
    paint.background_light = 0xffff_ffff
    scene.paints[7] = paint
    host.style(7)
    check(host.layers[7]?.superlayer === target.superview?.layer && host.independentPaint(7) == nil, "border")
    scene.paints[7] = nil
    scene.gradient = nil
    host.style(7)
    check(host.poolRemovedView(7, box), "pool")
    let plain = host.takePooledView(SceneBox.self)
    check(plain === box && box.subviews.isEmpty, "pooled mirror")
    applyBoxEdges(box, 8)
    let paired = host.detachRecycledViews([(7, 9)])
    host.adoptRecycledViews(paired)
    check(box.subviews.isEmpty && box.tag == 9, "paired mirror")
    host.views[7] = box
    host.addSubview(box)
    let field = Field(frame: box.bounds)
    box.addSubview(field)
    check(field.becomeFirstResponder(), "focus")
    applyBoxEdges(box, 8)
    check(field.isFirstResponder && field.superview === boxEdgeContent(box), "focus at the start")
    host.adoptRecycledViews(host.detachRecycledViews([(7, 9)]))
    check(field.isFirstResponder && field.superview === box, "focus of a paired row")
    applyBoxEdges(box, 8)
    check(field.isFirstResponder && field.superview === boxEdgeContent(box), "focus of the next row")
    // Each paint moves whole when the extension stops and starts again.
    host.views[7] = box
    var plainFill = ExactScenePaint()
    plainFill.background_light = 0xff00_00ff
    plainFill.background_dark = 0xff00_00ff
    func own(_ layer: CALayer) -> [CALayer] {
      (layer.sublayers ?? []).filter { !($0.delegate is UIView) }
    }
    for (name, row) in [("fill", plainFill), ("border", paint), ("gradient", nil)] {
      (scene.paints[7], scene.gradient) = (row, row == nil ? gradient : nil)
      for edges: UInt32 in [8, 0, 8] {
        let old = boxEdgeFace(box).layer
        applyBoxEdges(box, edges)
        host.style(7)
        let face = boxEdgeFace(box).layer
        let shown = name == "fill" ? face.backgroundColor != nil
          : name == "border"
            ? host.layers[7]?.superlayer === (edges == 0 ? box.superview!.layer : face)
          : own(face).contains { $0 is CAGradientLayer && $0.frame == box.bounds }
        check(shown, "\(name) for \(edges)")
        check(edges == 0 || old === face || (old.backgroundColor == nil && own(old).isEmpty), "\(name) left behind")
      }
    }
    // The bands follow the page that the box or an ancestor moves to.
    let pages = [CGFloat(40), 15].map { inset in
      let page = UIViewController()
      page.view.frame = host.bounds
      page.additionalSafeAreaInsets.left = inset
      owner.addChild(page)
      host.addSubview(page.view)
      page.didMove(toParent: owner)
      return page
    }
    let line = UIView(frame: host.bounds)
    func bands(_ inset: CGFloat, _ step: String) {
      window.layoutIfNeeded()
      let mirror = box.subviews[0]
      check(mirror.frame.minX == -inset && mirror.frame.maxX == box.bounds.maxX, "\(step) \(mirror.frame)")
    }
    box.frame.origin = .zero
    pages[0].view.addSubview(box)
    bands(40, "mount")
    pages[1].view.addSubview(box)
    bands(15, "box moved")
    pages[0].view.addSubview(line)
    line.addSubview(box)
    bands(40, "box moved into a row")
    pages[0].view.addSubview(box)
    line.addSubview(box)
    bands(40, "box moved within the page")
    pages[1].view.addSubview(line)
    bands(15, "row moved")
    pages[0].additionalSafeAreaInsets.left = 15
    pages[0].view.addSubview(line)
    bands(15, "row moved to the same inset")
    pages[0].additionalSafeAreaInsets.left = 30
    bands(30, "the new page changed its inset")
    // The old owner stays an ancestor of the scroller.
    let scroll = UIScrollView(frame: CGRect(x: 10, y: 0, width: 300, height: 300))
    pages[0].view.addSubview(scroll)
    scroll.addSubview(line)
    bands(20, "row moved into a scroller")
    pages[0].view.addSubview(line)
    bands(30, "row moved out of a scroller")
    if !failures.isEmpty {
      print("Failed", failures)
      exit(2)
    }
    print("Chart passed")
  }
}
"#;
    fs::write(&harness, [BOX_HOST, COLOUR_SCOPE_HOST, chart].concat()).unwrap();
    let apple = root().join("apple");
    compile_scene_with_defines(
        &[
            &apple.join("swift/Style.swift"),
            &apple.join("swift/ColourScopes.swift"),
            &apple.join("swift/RowRecycle.swift"),
            &apple.join("gradient/NativeGradient.swift"),
            &apple.join("gradient/UIKitGradient.swift"),
            &apple.join("shadow/GroupOpacity.swift"),
            &apple.join("image-pipeline/EdgeBands.swift"),
            &apple.join("image-pipeline/BoxEdges.swift"),
            &harness,
        ],
        &bin,
        false,
        true,
        &["COLOUR_SCOPES"],
    );
    let sim = Simulator::named("extended-box").unwrap();
    let out = simctl(&["spawn", &sim.id, bin.to_str().unwrap()]).unwrap();
    assert!(out.contains("Chart passed"));
}
