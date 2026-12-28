use super::*;

#[test]
fn macos_p1_incremental_hit_testing_field_ime_and_subsystem_regressions_hold() {
    let cfg = MacosAppConfig::defaults_for("Check");
    let applier = include_str!("../../swift/Applier.swift");
    let controls = include_str!("../../swift/Controls.swift");
    let row_recycle = include_str!("../../swift/RowRecycle.swift");
    let text = include_str!("../../swift/Text.swift");
    let glyph = include_str!("../../swift/GlyphText.swift");
    let fonts = include_str!("../../swift/Fonts.swift");
    let input = include_str!("../../swift/Input.swift");
    let drag_drop = include_str!("../../swift/DragDrop.swift");
    let field = include_str!("../../swift/Field.swift");
    let session = include_str!("../../swift/SessionView.swift");
    let control_srv = include_str!("../../swift/ControlServer.swift");
    let images = include_str!("../../swift/Images.swift");
    let wake = include_str!("../../swift/Wake.swift");
    let world = include_str!("../../swift/WorldView.swift");
    let video = include_str!("../../swift/VideoView.swift");
    let scroll = include_str!("../../swift/Scroll.swift");
    let transport = include_str!("../../swift/TransportHost.swift");
    let origin = include_str!("../../swift/OriginStartup.swift");
    let vectors = include_str!("../../swift/Vectors.swift");
    let snapshot = include_str!("../../swift/Snapshot.swift");
    let build_rs = include_str!("../../src/build.rs");

    // 1. Incremental side-table removals, property resets, CAShapeLayer reuse, and recycle resets.
    assert!(
        applier.contains(
            "r.table != SceneTable.node.rawValue && r.table != SceneTable.entry.rawValue"
        ),
        "Applier must dirty nodes on non-Node/non-Entry side-table removals"
    );
    assert!(
        controls.contains("!(fillLayer is CAShapeLayer)"),
        "SceneBoxView.updateLayer must not reuse a CAShapeLayer for uniform-radius CALayer fills"
    );
    assert!(controls.contains("removeAppMaterialFromBox(self)"));
    assert!(controls.contains("appearance = nil"));
    assert!(
        applier.find("leaveHover {").unwrap()
            < applier.find("var transitions = MacTransitions").unwrap()
    );
    assert!(row_recycle.contains("view.setAccessibilityIdentifier(\"\")"));
    assert!(row_recycle.contains("view.appearance = nil"));
    assert!(scroll.contains("host?.clearMacScrollReports(for: oldId)"));
    assert!(text.contains("setAccessibilityIdentifier(\"\")"));
    assert!(glyph.contains("setAccessibilityIdentifier(\"\")"));
    assert!(images.contains("setAccessibilityIdentifier(\"\")"));
    assert!(vectors.contains("setAccessibilityIdentifier(\"\")"));
    assert!(video.contains("setAccessibilityIdentifier(\"\")"));

    let full_plan = contract::compile(
        r##"routes nav:
  home "/" Home:
    detail "/detail" Detail
  notfound Home
component App:
  state query = ""
  action edit(v: string):
    query = v
  action save:
    query = ""
  view:
    main:
      header:
        button "Save" press=save
      outlet
      input value=query input=edit placeholder="Find" aria-label="Find"
      scroll height=100 width=200:
        text "Row" white-space="nowrap"
      image "https://img.example/a.png" alt="Logo" width=40 height=40
component Home:
  view:
    column color-scheme="dark" backgroundMaterial="regular":
      text "Home"
component Detail:
  view:
    text "Detail"
"##,
    )
    .unwrap();
    let mut sel_full = select_for_plan(&full_plan, &cfg, false);
    sel_full.nav_chrome = true;
    let (_, links_full) = emit_links(&sel_full);
    assert!(
        links_full.contains("field.applyPlaceholder(hints?.placeholder ?? \"\", colour: phColor"),
        "SceneTextField must reset placeholder when FieldHints is removed"
    );
    assert!(
        links_full.contains("let paint = snapshot.row(id, .paint) ?? ExactScenePaint()")
            && links_full.contains("scroll.fill = (paint.background_light, paint.background_dark)")
            && links_full.contains("scroll.applyRoundedClip("),
        "configureMacScrollView must clear the fill and clip when Paint is removed"
    );
    assert!(
        links_full.contains("removeAppMaterialFromBox(box)"),
        "applyAppMaterialOnBox must remove MacMaterialView when Material is removed"
    );
    assert!(
        links_full.contains("host.installedColourScopes.remove(id)")
            && links_full.contains("host.refreshAppearances(in:"),
        "applyAppColourScopes must reset view.appearance = nil when ColourScope is removed"
    );

    // 2. Hit-testing, modality, DragDrop Y-flip, Tab loop, nowrap/whitespace, custom fonts, Dark Mode.
    assert!(glyph.contains("override var acceptsFirstResponder: Bool { false }"));
    assert!(glyph.contains("isInsidePressableControl"));
    assert!(glyph.contains("if !sameGlyphs {"));
    assert!(
        !controls.contains("alphaValue > 0.001"),
        "SceneBoxView.hitTest must keep opacity: 0 nodes hittable"
    );
    assert!(controls.contains("zPosition"));
    assert!(controls.contains("clipMaskLayer"));
    assert!(include_str!("../../swift/WindowHit.swift").contains("expandedHitBounds.contains("));
    assert!(applier.contains("SceneLinkTextView(nodeId: id, frame: .zero)"));
    assert!(drag_drop.contains("view.contentHit(at: point)"));
    assert!(input.contains("!view.isHiddenOrHasHiddenAncestor"));
    assert!(snapshot.contains("func isAccessibilityHidden(_ id: UInt32)"));
    assert!(text.contains("macWhitespaceIsPreLine(whitespace)"));
    assert!(text.contains("resolveMacCustomFont("));
    assert!(text.contains("override func viewDidChangeEffectiveAppearance()"));
    assert!(text.contains("func macViewIsDark(_ view: NSView) -> Bool"));
    assert!(applier.contains("clamp: Int(clampInfo.clamp)"));
    assert!(text.contains("macWhitespaceIsNowrap(whitespace) ? 1 : clamp"));
    assert!(fonts.contains("postScriptName"));
    let appearance = "macAppearanceScope(view).map(macAppearanceIsDark) ?? host.isDarkAppearance";
    let (_, themed) = links_full.split_once(appearance).unwrap();
    assert!(themed.contains("applyMacFieldBox(field, node, snapshot, dark)"));
    assert!(themed.contains("applyMacFieldBox(areaScroll, node, snapshot, dark,"));
    assert!(links_full
        .contains("let drawing = macViewAppearance(imgView.superview == nil ? host : imgView)"));
    assert!(links_full.contains("macWhitespaceIsPreLine"));

    // 3. Field IME pendingValue, fieldPolicy/changeOnly, placeholder clear, and re-entrant take().
    let (_, apply) = field
        .split_once("func applyControlledValue(_ value: String)")
        .unwrap();
    let (before_update, _) = apply.split_once("lastAuthoredValue = value").unwrap();
    assert!(
        before_update.contains("if isComposing"),
        "SceneTextField.applyControlledValue must check isComposing before updating lastAuthoredValue"
    );
    assert!(field.contains("pendingValue = nil"));
    assert!(field.contains("var changeOnly = false"));
    assert!(field
        .contains("if placeholderAttributedString != nil { placeholderAttributedString = nil }"));
    assert!(
        links_full.contains("draft.changeOnly = policy && node.flags & SceneFlag.fieldInput == 0")
    );
    assert!(
        !applier.contains("updatePointerTarget("),
        "Applier.apply must not call updatePointerTarget before exact_session_acknowledge"
    );
    let ack_idx = session
        .find("acknowledgeAppRevision(self, session, &ack)")
        .unwrap();
    let ptr_idx = session.find("updatePointerTarget(windowPoint:").unwrap();
    assert!(
        ack_idx < ptr_idx,
        "SessionView.take must run updatePointerTarget after acknowledgeAppRevision"
    );
    assert!(
        session.contains("if revision.header.whole == 0 && refused {\n        take()"),
        "SessionView.take must retry take() after refusing an incremental delta"
    );

    // 4. ControlServer, Images, Wake, WorldView, VideoView, Scroll, Toolbar, Transport, Dev restamp, OriginStartup.
    assert!(control_srv.contains("SO_NOSIGPIPE"));
    assert!(control_srv.contains("setCancelHandler"));
    assert!(control_srv.contains("queue: ioQueue"));
    assert!(!control_srv.contains("makeReadSource(fileDescriptor: fd, queue: .main)"));
    assert!(images.contains("self.flights[request] === flight"));
    assert!(images.contains("decodeNextWaiterGroup"));
    assert!(images.contains("evictDiskCacheIfNeeded"));
    assert!(images.contains("parseDiskMeta"));
    assert!(links_full.contains("#if DEVELOPMENT\n    let args = ProcessInfo.processInfo.arguments\n    if let idx = args.firstIndex(of: \"--transport-origin\")"));
    assert!(wake.contains("self.timer === source"));
    assert!(wake.contains("sameAppDeadlineArm(armedToken, token)"));
    assert!(wake.contains("clampedMicros"));
    assert!(world.contains(
        "audio.attachIfReady(worldHandle: handle, active: window != nil && !suspended && visible)"
    ));
    assert!(!world.contains("?? CAMetalLayer()"));
    assert!(!world.contains("layer = CAMetalLayer()"));
    assert!(world.contains("exact_world_set_visible"));
    assert!(world.contains("exact_world_set_suspended"));
    assert!(world.contains("exact_world_ended"));
    assert!(world.contains("viewDidChangeBackingProperties"));
    assert!(world.contains("Unmanaged<MacWorldWake>.fromOpaque(wakePtr).release()"));
    assert!(video.contains("scheme == \"https\" || scheme == \"http\""));
    assert!(video.contains("ExactAppFiles.bundledMedia("));
    assert!(video.contains("queuePlayer.observe(\\.currentItem"));
    assert!(!video.contains("natural.width / scale"));
    assert!(scroll.contains("wheelState.unsentBegan != nil"));
    assert!(scroll.contains("momentum.isEmpty && wheelState.parentIncarnation != nil"));
    assert!(scroll.contains("target.incarnation == incarnation"));
    assert!(scroll.contains("horizontalScroller?.hitPart == .knob"));
    assert!(scroll.contains("verticalScroller?.hitPart == .knob"));
    assert!(scroll.contains("axis == .horizontal && range.width > 0"));
    assert!(scroll.contains("axis == .vertical && range.height > 0"));
    assert!(links_full
        .contains("th.sync(items: items, showBack: showBack, search: search, segments: segments)"));
    assert!(links_full.contains("win.toolbar === toolbar"));
    assert!(!links_full.contains("snapshot.all"));
    assert!(links_full.contains("activeRoutes.contains(action.route)"));
    assert!(transport.contains("Bundle.main.bundleIdentifier"));
    assert!(transport.contains("carrier.openKept(location: location, kept: kept)"));
    assert!(session.contains("openAppSession(self, raw, startURL)"));
    let select_rs = include_str!("../../src/select.rs");
    assert!(select_rs.contains("video: true [hint] from exact_core_link::plan_uses_video(plan)"));
    assert!(build_rs.contains("let candidate_bundle = stage.path().join(&name)"));
    assert!(build_rs.contains("let contents = candidate_bundle.join(\"Contents\")"));
    assert!(build_rs.contains("compiled.stage(&app_dir, &contents,"));
    let presentation = include_str!("../../src/presentation.rs");
    assert!(presentation.contains("fs::write(contents.join(\"Info.plist\"), plist)"));
    assert!(origin.contains("Int(min(ns, UInt64(Int.max)))"));
}
