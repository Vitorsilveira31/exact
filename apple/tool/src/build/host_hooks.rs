//! The hooks that the UIKit host calls, chosen by what the app uses.
use super::*;

impl SwiftHooks {
    pub(crate) fn select_event_fields(&mut self, plan: &exact_plan::Plan, reloadable: bool) {
        let reads = |record, name| reloadable || plan.optional_fields(record).any(|f| f == name);
        let caps = r#"getModifierState("CapsLock")"#;
        self.press_detail = reloadable || plan.reads_mouse_record();
        self.focus_pairs = reloadable || plan.reads_focus_pairs();
        self.press_activation =
            self.press_detail || selection::has_role(plan, &["option", "treeitem", "gridcell"]);
        self.key_target = reads("KeyboardEvent", "target");
        self.press_pointer = reads("MouseEvent", "pointerType");
        self.key_caps = reads("KeyboardEvent", caps);
        self.press_caps = reads("MouseEvent", caps);
    }

    pub(in crate::build) fn checks_script(&self) -> bool {
        match self.delivery {
            DeliveryHooks::None => false,
            DeliveryHooks::Account { script } => script,
            DeliveryHooks::View | DeliveryHooks::Origin => self.ibex_carrier,
        }
    }

    pub(super) fn emit_host_hooks(&self, out: &mut String) {
        gesture_hooks::emit_host_hooks(out, self);
        if self.press_detail {
            let _ = writeln!(out, "let sendsPressPointer = {}", self.press_pointer);
            let _ = writeln!(out, "let sendsPressCaps = {}", self.press_caps);
        }
        if self.field_keys {
            out.push_str(if self.key_target {
                "struct HeldKeyFocus { let id: UInt32? }\n"
            } else {
                "struct HeldKeyFocus { init(id: UInt32?) {}\n  var id: UInt32? { nil } }\n"
            });
            let _ = writeln!(out, "let sendsKeyTarget = {}", self.key_target);
            let _ = writeln!(out, "let sendsKeyCaps = {}", self.key_caps);
        }
        if self.menu_commands {
            let _ = writeln!(
                out,
                "private let menuDisplayNone: UInt32 = {}",
                exact_scene::state::DISPLAYNONE
            );
        }
        // A fullscreen route takes the host out of the window. These still work above it.
        let covered =
            self.window_host && (self.menu_commands || self.undo_button || self.pad_buttons);
        let collection = self.local_collection || self.account_view;
        let quick_actions = self.icon_rows || self.icon_items;
        swift_sources! { out;
            !self.window_host => ["extension SessionView { @inline(__always) func navigationAccessibility(_ content: () -> [Any]) -> [Any]? { content() } }\n"];
            self.surfaces => ["@MainActor @inline(__always) func isSpokenSurface(_ view: SessionView, _ child: UIView) -> Bool { (child as? SurfaceView)?.isSpoken == true }\n"];
            self.moving_mounts => [include_str!("../../../swift/MovingMounts.swift")];
            self.ordered_materials => [include_str!("../../../glass/MaterialMounts.swift")];
            self.recycled_glass_groups => [include_str!("../../../glass/GroupMounts.swift")];
            self.press_detail => [include_str!("../../../press/PressDetail.swift")]
                else "extension SessionView { @objc func press(_ control: UIControl) { controlPress(control, value: \"\") } }\n";
            self.shortcuts || self.accessibility_actions || self.paragraph_selection => [include_str!("../../../keyboard/CommandTarget.swift")];
            self.list_rotors && self.scene_content => [include_str!("../../../accessibility/PageRotors.swift")];
            self.accessibility_actions => [
                include_str!("../../../accessibility/SystemActions.swift"),
                swift(self.scene_content, include_str!("../../../accessibility/PageActions.swift"), ""),
                swift(self.alerts, include_str!("../../../accessibility/BannerActions.swift"),
                    "extension UIControl { fileprivate func inActionBanner(over container: UIView) -> Bool { false } }\n")
            ];
            self.shortcuts => [
                include_str!("../../../keyboard/Shortcuts.swift"),
                swift(self.menu_commands, include_str!("../../../system-bars/MenuCommands.swift"), ""),
                swift(self.undo_button, include_str!("../../../keyboard/UndoButton.swift"), ""),
                swift(self.pad_buttons, include_str!("../../../keyboard/PadInputs.swift"), ""),
                swift(self.pad_buttons, include_str!("../../../keyboard/PadKeys.swift"), ""),
                swift(self.pad_buttons, include_str!("../../../keyboard/PadButtons.swift"), ""),
                swift(self.pad_buttons && self.field_keys, include_str!("../../../keyboard/PadHolds.swift"), ""),
                swift(self.pad_buttons && self.field_keys, include_str!("../../../keyboard/PadEvent.swift"), ""),
                swift(self.pad_buttons, swift(self.field_keys,
                    include_str!("../../../keyboard/PadInput.swift"),
                    include_str!("../../../keyboard/PadPress.swift")), ""),
                "private func shortcutBarItem(_ scene: Snapshot, _ id: UInt32) -> Bool { ",
                swift(self.native_hints, "scene.row(id, .chromeitem) as ExactSceneChromeItem? != nil", "false"),
                " }\nprivate func shortcutMenuOnly(_ scene: Snapshot, _ id: UInt32) -> Bool { ",
                swift(self.selection_actions, "scene.isMenuOnly(id)", "false"),
                " }\nextension ScreenController { fileprivate var shortcutWindow: UIWindow? { viewIfLoaded?.window",
                swift(covered, " ?? soleSession?.modals.presentedWindow", ""),
                " } }\n@MainActor private func shortcutEditor(_ host: SessionView) -> UITextInput? { ",
                swift(self.field, swift(covered,
                    "KeyboardHost.firstResponder(in: host.window ?? host.modals.presentedWindow ?? host) as? UITextInput",
                    "KeyboardHost.firstResponder(in: host.window ?? host) as? UITextInput"), "nil"),
                " }\n"
            ];
            quick_actions && !collection => ["typealias IconScreen = ScreenController\n", include_str!("../../../quick-actions/Launch.swift")];
            quick_actions && collection => [
                swift(self.account_view, "typealias IconScreen = AccountOriginStartup\n", "typealias IconScreen = OriginStartup\n"),
                include_str!("../../../quick-actions/Collection.swift")
            ];
            self.icon_items && !self.icon_rows => ["@MainActor private func holdIconRow(_: IconScreen, _: UIApplicationShortcutItem) {}\n@MainActor private func pressIconRow(_: IconScreen, _: UIApplicationShortcutItem) -> Bool { false }\n"];
            self.icon_rows => [
                include_str!("../../../quick-actions/IconMenu.swift"),
                "@MainActor private func iconSession(_ screen: IconScreen) -> SessionView? { ",
                swift(collection, "screen.mounted", "screen.soleSession"),
                " }\n@MainActor private func iconLocation(_ session: UnsafeMutableRawPointer) -> String { ",
                swift(self.window_host, "stringBytes { exact_session_url(session, $0) }", "\"/\""),
                " }\n",
                "@MainActor private func iconRowSymbol(_ host: SessionView, _ scene: Snapshot, _ id: UInt32) -> String? { ",
                swift(self.images, "(scene.row(id, .imagesource) as ExactSceneImageSource?)?.kind == 2 ? host.currentImageSource(scene, id) : nil", "nil"),
                " }\n@MainActor private func iconRowLink(_ host: SessionView, _ scene: Snapshot, _ id: UInt32) -> String? { ",
                swift(self.hrefs, "(scene.row(id, .href) as ExactSceneHref?)?.external == 0 ? scene.hrefValue(id) : nil", "nil"),
                " }\n@MainActor private func iconRowPage(_ host: SessionView, _ id: UInt32) -> Bool { ",
                swift(self.window_host, "host.entryByNode[id] != nil", "false"),
                " }\n"
            ];
            self.uses_menu_interactions() => ["@MainActor func hasMenuInteraction(_ view: UIView) -> Bool { view.interactions.contains { $0 is UIContextMenuInteraction || $0 is UIEditMenuInteraction } }\n"]
                else "@MainActor @inline(__always) func hasMenuInteraction(_ view: UIView) -> Bool { false }\n";
            self.colour_scopes => [
                "@MainActor @inline(__always) func routeScopeRoot(_ host: SessionView, _ visit: UInt64) -> UIView? { ",
                swift(self.window_host, "host.controllers[visit]?.viewIfLoaded", "nil"), " }\n",
                swift(self.window_host, include_str!("../../../system-bars/BarScheme.swift"), "")
            ];
            self.scene_content => [
                "typealias SceneContentBase = ",
                swift(self.hatches && !self.colour_scopes, "HatchSceneContentBase", "UIView"), "\n"
            ];
        }
        out.when(self.appearance && !self.colour_scopes, "extension SceneBox { @inline(__always) func refreshScopedPaint(after _: UITraitCollection?) {} }\n");
        macro_rules! view_test {
            ($name:literal, $body:literal; $($enabled:expr => $case:literal);+ $(;)?) => {{
                let cases = crate::build::selected([$(($enabled, $case)),+]).collect::<Vec<_>>();
                let result = if cases.is_empty() { "false".to_owned() } else { format!($body, cases.join(" || ")) };
                writeln!(out, "@inline(__always) func {}(_ view: UIView) -> Bool {{ {result} }}", $name).unwrap();
            }};
        }
        if self.test_identifiers {
            view_test! { "isSceneContentPublisher", "{}"; self.scene_content => "view is SceneContent" }
            let scroll_only = self.scroll_only_automation_seed;
            swift_sources! { out;
                scroll_only => ["@available(iOS 17.0, *) extension UIView {\n  func rootAutomationList(_ elements: [Any]) -> [Any] { automationList(elements) }\n}\n@available(iOS 17.0, *) @MainActor @inline(__always) func containerAutomationList(_ view: UIView, _ elements: [Any]) -> [Any] { isSceneContentPublisher(view) ? view.automationList(elements) : elements }\n"]
                    else include_str!("../../../swift/AutomationList.swift");
                scroll_only && self.scroll => [include_str!("../../../swift/AutomationScroll.swift")];
                scroll_only && !self.scroll => ["@available(iOS 17.0, *) extension UIView {\n  @inline(__always) func automationList(_ elements: [Any]) -> [Any] { elements }\n}\n"];
                !scroll_only && (self.scroll || self.native_views) => [include_str!("../../../native-views/AutomationOrder.swift")];
            }
        } else {
            out.push_str(include_str!("../../../swift/NoTestIdentifiers.swift"));
        }
        if self.appearance {
            view_test! { "isSceneScrollSurface", "{}"; self.scroll || self.notes_acceptance => "view is SceneScroll" }
            view_test! { "hasGestureBridge", "view.gestureRecognizers?.contains(where: {{ {} }}) == true";
                self.gestures => "$0 is ExactGestureBridge";
                self.gestures => "$0 is ExactReorderRecognizer";
                self.gestures => "$0 is ExactHeightDrag";
                self.transform => "$0 is ScrollPolicyPan";
            }
        }
        // The drive entry and the development listener read turn records from the
        // first. Only a development or acceptance product compiles either, so only
        // its session keeps them.
        let keeps = self.development || self.has_acceptance();
        let record = swift(keeps, "exact_session_keep_turns(session)", "");
        writeln!(out, "@inline(__always) func keepTurnRecords(_ session: UnsafeMutableRawPointer) {{ {record} }}").unwrap();
        out.when(self.typography, "@MainActor @inline(__always) func clearAttributedForTypography(_ view: SessionView, _ label: UILabel) { view.clearAttributedWithoutKernScan(label) }\n");
        out.when(self.typography && self.row_recycle, "@MainActor @inline(__always) func resetRecycledLabel(_ view: SessionView, _ child: UIView) { view.resetRecycledTypography(child) }\n");
        if self.typography && (self.button || self.field || self.select_control) {
            // A native control draws its own title; a label it holds draws nothing.
            view_test! { "drawsItsOwnText", "{}";
                self.button || self.select_control => "view is UIButton";
                self.field => "view is UITextField";
                self.field && self.textarea => "view is UITextView";
            }
        }
        out.when(self.field && !self.field_selection, NO_SELECTION);
        out.when(self.field && self.textarea, "@MainActor @inline(__always) func applyTextAreaGate(_ view: SessionView, _ child: UIView, enabled: Bool, node: ExactSceneNode) { if let area = child as? SceneTextArea { area.textInputApplyEnabled(enabled, editable: node.flags & SceneFlag.editable != 0, readonly: node.flags & SceneFlag.fieldReadonly != 0) } }\n");
        if self.window_host && !self.live_routes() && !self.route_sheet_sizes.is_empty() {
            out.push_str("@MainActor func configureRouteSheet(_ view: SessionView, _ route: UInt32, _ nav: UINavigationController) {\n  switch route {\n");
            for &(route, form, width) in &self.route_sheet_sizes {
                let style = if form { "formSheet" } else { "pageSheet" };
                let _ = writeln!(
                    out,
                    "  case {}: nav.modalPresentationStyle = .{style}",
                    route.0 + 1
                );
                if let Some(width) = width {
                    // Leave the full presentation height available to UIKit's detents.
                    let _ = writeln!(out, "    nav.preferredContentSize = CGSize(width: {width:?}, height: view.bounds.height)");
                }
            }
            out.push_str("  default: nav.modalPresentationStyle = .automatic\n  }\n}\n");
        }
        if self.live_routes() {
            out.push_str(include_str!("../../../swift/LoadedRoutes.swift"));
        } else {
            window_hooks::emit_initial_detent_hook(out, self.window_host, &self.route_detents);
        }
        window_hooks::emit_sheet_options(out, self);
        self.emit_control_hooks(out);
        if !self.background_colours.is_empty() {
            out.push_str(&crate::build::system_colours::backgrounds(
                &self.background_colours,
            ));
        }
        if self.switch_control {
            out.push_str(&crate::build::swift_link::switch_hooks(self.colour_scopes));
        }
        out.when(self.vectors, "@MainActor @inline(__always) func isVectorViewHook(_ view: SessionView, _ child: UIView) -> Bool { child is SceneVectorView }\n");
        out.when(self.tier2_text, "@MainActor @inline(__always) func isGlyphTextHook(_ view: SessionView, _ child: UIView) -> Bool { child is GlyphTextView }\n");
        self.emit_media_hooks(out);
        // These views have content that the scene does not describe.
        let contained = [
            (self.native_views, "child is SceneNativeViewContainer"),
            (self.reader.is_some(), "isReader(child)"),
        ];
        let contained: Vec<_> = contained.iter().filter(|c| c.0).map(|c| c.1).collect();
        if !contained.is_empty() {
            let contained = contained.join(" || ");
            let _ = writeln!(out, "@MainActor @inline(__always) func isNativeViewHook(_ view: SessionView, _ child: UIView) -> Bool {{ {contained} }}");
        }
        swift_sources! { out;
            self.back_display => [include_str!("../../../title/BackTitle.swift")]
                else include_str!("../../../title/NoBackTitle.swift");
            self.bar_groups || self.bar_placement => [include_str!("../../../panes/BarCommands.swift")];
            self.bar_groups => [include_str!("../../../panes/BarGroups.swift")] else "";
            self.bar_placement => [include_str!("../../../panes/BarPlacement.swift")]
                else "@inline(__always) var barPlacementMask: UInt32 { 0 }\n\
                @MainActor @inline(__always) func installBarPlacements(_: UINavigationItem, _: [UIBarButtonItem], _: [UIBarButtonItem]) {}\n";
            self.bar_priority => [include_str!("../../../panes/BarPriority.swift")]
                else "@MainActor @inline(__always) func applyBarPriority(_: UIBarButtonItem, _: UInt32) {}\n";
            self.bar_axis => [include_str!("../../../panes/BarAxis.swift")]
                else "@MainActor @inline(__always) func applyBarAxis(_ item: UIBarButtonItem, _ flags: UInt32) {}\n";
            self.header_default => [include_str!("../../../confirmation/BarConfirmation.swift")]
                else "@MainActor @inline(__always) func applyBarConfirmation(_ item: UIBarButtonItem, _ scene: Snapshot, _ id: UInt32) -> Bool { false }\n\
                      @MainActor @inline(__always) func barRole(_ flags: UInt32) -> (item: UIBarButtonItem.SystemItem, word: String)? { nil }\n";
            self.chrome_prominence => [include_str!("../../../swift/ChromeProminence.swift")]
                else "@MainActor @inline(__always) func applyBarProminence(_ item: UIBarButtonItem, _ scene: Snapshot, _ id: UInt32) {}\n";
            self.button && self.destructive_button => [include_str!("../../../glass/ButtonRole.swift")];
            self.button && self.native_hints => ["func sceneButtonFace(_ s: Snapshot, _ id: UInt32) -> ButtonFaceOverride? {\n\
                 guard let r: ExactSceneButtonFace = s.row(id, .buttonface) else { return nil }\n\
                 return ButtonFaceOverride(style: r.style, controlSize: r.control_size, imagePlacement: r.image_placement, flags: r.flags, imagePadding: r.image_padding, insetTop: r.inset_top, insetRight: r.inset_right, insetBottom: r.inset_bottom, insetLeft: r.inset_left, cornerStyle: r.corner_style, cornerRadius: r.corner_radius, textAlign: r.text_align, lineBreak: r.line_break, tintLight: r.tint_light, tintDark: r.tint_dark)\n\
                 }\n"];
            self.material => ["@MainActor @inline(__always) func materialFace(_ view: SessionView, _ id: UInt32) { view.syncMaterialFace(id) }\n\
                 @MainActor @inline(__always) func materialMountTargetHook(_ view: SessionView, _ child: UIView) -> UIView { view.materialMountTarget(for: child) }\n\
                 @MainActor @inline(__always) func clipMaterialCornersHook(_ view: SessionView, _ id: UInt32, _ layer: CALayer?) { view.clipMaterialCorners(id, layer) }\n\
                 @MainActor @inline(__always) func retireMaterial(_ view: SessionView, _ id: UInt32, _ child: UIView, keepingDisplay: Bool) { view.retireMaterialView(id, child, keepingDisplay: keepingDisplay) }\n\
                 @MainActor @inline(__always) func resetRecycledMaterial(_ view: SessionView, _ id: UInt32, _ child: UIView) { view.resetRecycledMaterialView(id, child) }\n\
                 @MainActor @inline(__always) func refreshMaterialAppearanceHook(_ view: SessionView) { view.refreshMaterialAppearance() }\n\
                 @MainActor @inline(__always) func closeMaterialHost(_ view: SessionView) { view.detachMaterialHost() }\n"];
            self.progressive_blur => ["@MainActor @inline(__always) func progressiveBlurHook(_ view: UIVisualEffectView, _ radius: Float?) { ProgressiveBlur.set(view, radius) }\n\
                 @MainActor @inline(__always) func layoutProgressiveBlurHook(_ view: UIVisualEffectView) { ProgressiveBlur.layout(view) }\n"];
            self.box_shadow && !self.alpha_shadow => ["struct AlphaShadow {\n\
                 func update(_: [ShadowLayer]) {}\n\
                 func mount(_: UIView?) -> Bool { false }\n\
                 func paint(_: (CALayer, ShadowLayer) -> Void) {}\n\
                 }\n"];
            self.box_shadow => ["@MainActor @inline(__always) func boxShadowFaceHook(_ view: SessionView, _ id: UInt32) { view.syncBoxShadow(id) }\n\
                 @MainActor @inline(__always) func mountBoxShadowHook(_ view: SessionView, _ id: UInt32) { view.syncBoxShadow(id) }\n\
                 @MainActor @inline(__always) func retireBoxShadowHook(_ view: SessionView, _ id: UInt32) { view.retireBoxShadow(id) }\n\
                 @MainActor @inline(__always) func resetRecycledBoxShadow(_ view: SessionView, _ id: UInt32) { view.retireBoxShadow(id) }\n\
                 @MainActor @inline(__always) func syncBoxShadowTransformHook(_ view: SessionView, _ id: UInt32, _ transform: CATransform3D) { view.syncBoxShadowTransform(id, transform) }\n\
                 @MainActor @inline(__always) func refreshBoxShadowAppearanceHook(_ view: SessionView) { view.refreshBoxShadowAppearance() }\n\
                 @MainActor @inline(__always) func closeBoxShadowHost(_ view: SessionView) { view.detachBoxShadowHost() }\n"];
        }
        if self.transform {
            gesture_hooks::emit_pan(out, self.layout_pan);
            out.push_str(
                "@MainActor @inline(__always) func applyTransformOnlyHook(_ view: SessionView, _ revision: SceneRevision, _ tables: UInt64, _ whole: Bool) -> Bool { view.tryApplyTransformOnly(revision, tables: tables, whole: whole) }\n\
                 @MainActor @inline(__always) func applyTransformDeltaHook(_ view: SessionView, _ revision: SceneRevision) { view.applyTransformDelta(revision) }\n\
                 @MainActor @inline(__always) func cornerCurveHook(_ view: SessionView, _ id: UInt32) -> CALayerCornerCurve { view.cornerCurve(id) }\n\
                 @MainActor @inline(__always) func syncTransformHook(_ view: SessionView, _ id: UInt32) { view.syncTransform(id) }\n\
                 @MainActor @inline(__always) func retireTransformHook(_ view: SessionView, _ id: UInt32, keepingDisplay: Bool) { view.retireTransform(id, keepingDisplay: keepingDisplay) }\n\
                 @MainActor @inline(__always) func resetRecycledTransform(_ view: SessionView, _ id: UInt32, _ child: UIView) { view.resetRecycledTransformView(id, child) }\n\
                 @MainActor @inline(__always) func closeTransformHost(_ view: SessionView) { view.detachTransformHost() }\n",
            );
        }
        crate::build::motion::emit_effect_hooks(out, self);
        out.when(
            self.native_tab_bar && self.button_hints,
            r"@MainActor @inline(__always)
func withTabHints(_ host: SessionView, _ scene: Snapshot, _ update: ((UInt32) -> String?) -> Void) {
  update { host.controlHint($0, scene) }
}
",
        );
        out.when(
            self.remote_tab_icons,
            "@MainActor func tabShowsImage(_ host: SessionView, _ id: UInt32) -> Bool {
  (host.snapshot?.row(id, .covered) as ExactSceneCovered?)?.whole == 1
}
",
        );
        swift_sources! { out;
            self.typography && self.middle_ellipsis => ["@inline(__always) func cutsMiddle(_ overflow: UInt32) -> Bool { overflow == SceneKernelTextOverflow.exactmiddle.rawValue }\n"];
            // The tab host puts the shown stack in its place after the layout of the stacks.
            self.native_tab_bar => ["@MainActor @inline(__always) func syncTabBarHostHook(_ view: SessionView) {\n  view.syncTabBarHost()\n",
                super::swift(self.page_grounds, "  view.updateViewportGround()\n", ""), "}\n\
                 @MainActor @inline(__always) func layoutTabBarHostHook(_ view: SessionView) { view.layoutTabBarHost() }\n\
                 @MainActor @inline(__always) func attachTabBarControllerHook(_ view: SessionView, _ owner: UIViewController) { view.attachTabBarController(to: owner) }\n\
                 @MainActor @inline(__always) func tabBarOwnsOutletHook(_ view: SessionView, _ outlet: UInt32) -> Bool { view.tabBarOwnsOutlet(outlet) }\n\
                 @MainActor @inline(__always) func mountTabBarAccessoryHook(_ view: SessionView, _ id: UInt32, _ child: UIView, _ frame: CGRect, _ framing: Bool) -> Bool { view.mountTabBarAccessory(id, child, frame, framing) }\n\
                 @MainActor @inline(__always) func retireTabBarAccessoryHook(_ view: SessionView, _ id: UInt32) { view.retireTabBarAccessory(id) }\n\
                 @MainActor @inline(__always) func tabBarContentRectHook(_ view: SessionView) -> CGRect? { view.tabBarContentRect() }\n\
                 @MainActor @inline(__always) func appendTabBarAccessibility(_ view: SessionView, _ base: [Any]) -> [Any] { base + view.tabBarAccessibleViews() }\n\
                 @MainActor @inline(__always) func updateTabBarTestIdentifierHook(_ view: SessionView, _ id: UInt32, _ identifier: String?) { view.updateTabBarTestIdentifier(id, identifier) }\n\
                 @MainActor @inline(__always) func closeTabBarHost(_ view: SessionView) { view.detachTabBarHost() }\n"];
            self.custom_fonts => ["@MainActor @inline(__always) func prepareCustomFontsHook(_ view: SessionView) { view.prepareCustomFontsHost() }\n\
                 @MainActor @inline(__always) func resolveFontFamilyHook(_ view: SessionView, _ id: UInt32, _ fallback: UIFont) -> UIFont { view.resolveSessionFontFamily(id, fallback: fallback) }\n\
                 @MainActor @inline(__always) func closeCustomFontsHook(_ view: SessionView) { view.detachCustomFontsHost() }\n"];
        }
        if self.custom_fonts {
            out.when(self.text_styles, "@inline(__always) func resolveCustomMeasureFontHook(_ measurer: StyledTextMeasurer, _ family: UInt32, _ size: CGFloat, _ weight: UInt32, _ slant: UInt32) -> UIFont? { measurerCustomFontsHost(for: measurer).resolveUIFont(family: family, size: size, weight: weight, slant: slant) }\n");
            out.when(self.worker_engine, "@inline(__always) func resolveWorkerCustomFontHook(_ measurer: WorkerCoreTextMeasurer, _ family: UInt32, _ size: CGFloat, _ weight: UInt32, _ slant: UInt32) -> CTFont? { family >= 3 ? workerCustomFontsHost(for: measurer).resolveCTFont(family: family, size: size, weight: weight, slant: slant) : nil }\n");
        }
        swift_sources! { out;
            self.face_options => [include_str!("../../../fonts/FaceOptions.swift")]
                else include_str!("../../../fonts/FaceOptionsStub.swift");
            self.symbol_variants => [include_str!("../../../image-pipeline/SymbolVariant.swift")]
                else include_str!("../../../image-pipeline/SymbolVariantStub.swift");
        }
        out.when(
            self.font_lines && self.worker_engine && self.typography,
            include_str!("../../../worker/NormalLine.swift"),
        );
        out.when(
            self.line_room && self.worker_engine && self.typography,
            include_str!("../../../worker/LineRoom.swift"),
        );
        out.when(
            self.worker_engine && self.typography,
            include_str!("../../../worker/PrewrapHints.swift"),
        );
        self.emit_viewport_hooks(out);
        swift_sources! { out;
            self.images && self.row_recycle => ["func rebalanceImagePriorities(_ view: SessionView) { view.scheduleImagePriorityRebalance() }\n"];
            self.images && self.row_recycle && self.image_companion => [include_str!("../../../swift/ImageLookahead.swift")];
            self.images && self.appearance => ["@MainActor @inline(__always) func notifyScrollRebalanceImages(_ view: SessionView) { view.scheduleImagePriorityRebalance() }\n"];
            self.images && !self.grouped_rows => ["@inline(__always) func listSymbolConfiguration(_ snapshot: Snapshot, _ id: UInt32) -> UIImage.SymbolConfiguration? { nil }\n"];
            self.images && self.button => [
                include_str!("../../../image-pipeline/ButtonSymbol.swift"),
                "@MainActor @inline(__always) func buttonSymbolIdentityHook(_ view: SessionView, _ button: SceneButton) -> (UInt32, UInt32, String)? { view.buttonSymbolIdentity(button) }\n\
                 @MainActor @inline(__always) func queueButtonFaceSizeHook(_ view: SessionView, _ node: UInt32, _ generation: UInt32, _ source: String, _ size: CGSize?) { view.reportButtonFaceSize(node, generation, source, size) }\n"
            ];
            self.symbol_value => [include_str!("../../../image-pipeline/SymbolValue.swift")];
            self.symbol_replace => [include_str!("../../../symbol-replace/Image.swift")];
            self.symbol_replace && self.button => [include_str!("../../../symbol-replace/Button.swift")];
            self.images && self.symbol_paint => [
                exact_scene_images::SYMBOL_INK_SWIFT,
                include_str!("../../../image-pipeline/SymbolPaint.swift")
            ];
        }
        self.image_events.emit(out);
        out.when(self.later_rows, LATER_ROWS_HOOK);
        out.when(self.worker_engine, row_raster::WORKER_ENGINE_HOOKS);
        if self.row_raster {
            row_raster::emit_row_raster_hooks(out, self);
        }
        // Without delivery the session view's private generic fallbacks compile to nothing.
        let delivery_view = self.delivery == DeliveryHooks::View;
        let shared_delivery = self.window_host && self.in_app_abi && delivery_view;
        swift_sources! { out;
            delivery_view && !self.resident => [swift(
                self.canvas || self.worker_engine,
                include_str!("../../../delivery/swift/PlanCheck.swift"),
                include_str!("../../../delivery/swift/SessionCheck.swift"),
            )];
            self.checks_script() =>
                [include_str!("../../../delivery/swift/ScriptCheck.swift")];
            self.delivery != DeliveryHooks::None && !shared_delivery => [DELIVERY_HOOKS];
            self.delivery == DeliveryHooks::Origin => [ORIGIN_DELIVERY_HOOKS];
            matches!(self.delivery, DeliveryHooks::Account { .. }) => [account_delivery_hooks()];
            self.delivery != DeliveryHooks::None && self.vectors => [PLAN_FILE_HOOKS];
        }
        if let Some(hooks) = &self.auth {
            out.push_str(hooks);
        }
        if !self.header_search {
            crate::build::captured_inputs::no_header_search(out);
        } else if !self.owner.search_controls && !self.owner.reloadable {
            out.push_str("@inline(__always) func searchControlUpdate(_: Snapshot, _: Set<UInt32>, _: Set<UInt32>) -> Bool { false }\n");
            out.push_str("extension SearchEvents { @inline(__always) func syncSearchControls(_ host: SessionView, _ bar: UISearchBar, _ scene: Snapshot) {} }\n");
        } else if !self.select_control {
            out.push_str("extension SearchEvents { @inline(__always) func syncSearchScopes(_: SessionView, _: UISearchBar, _: Snapshot, _: ExactSceneChromeItem?) {} }\n");
        }
        window_hooks::emit_owner_hooks(out, self);
        out.when(
            (self.ibex_carrier || self.rust_queries) && !self.app_http,
            crate::build::APP_HTTP_STUB,
        );
        out.when(
            (self.ibex_carrier || self.rust_queries) && !self.app_socket,
            crate::build::APP_SOCKET_STUB,
        );
        out.when(
            self.app_http && !self.app_upload,
            crate::build::APP_UPLOAD_STUB,
        );
        out.when(
            self.app_http && !self.app_download,
            crate::build::APP_DOWNLOAD_STUB,
        );
        out.when(self.app_upload || self.app_download, "func requestFiles() -> ExactAppFiles { ExactAppFiles(home: NSHomeDirectory(), mac: nil) }\n");
        out.when(self.ibex_carrier,
            "func installIbexCarrier(_ screen: ScreenController, _ view: SessionView) { IbexCarrierHost.attach(screen.prepareIbexCarrier() as? IbexCarrierHost, to: view) }\n\
             func closeIbexCarrierHost(_ view: SessionView) { IbexCarrierHost.detach(from: view) }\n",
        );
        out.when(
            self.app_modules,
            crate::build::native_views::calls::notice(self.development),
        );
        out.when(
            self.native_controllers,
            "@inline(__always) func embedsControllers(_: NativeMount.Type) -> Bool { true }\n",
        );
        crate::build::native_views::calls::pump(
            self.app_modules,
            (self.ibex_carrier, self.rust_queries),
            self.native_views,
            self.hatches,
            out,
        );
        if self.window_host && self.in_app_abi {
            window_hooks::emit_app_hooks(out, shared_delivery, self.ibex_carrier);
        }
        out.push_str("extension ScreenController {\n");
        if self.ibex_carrier {
            if shared_delivery {
                out.push_str("  func prepareIbexCarrier() -> AnyObject? { WindowDelivery.current()?.makeCarrier() }\n");
            } else if self.delivery != DeliveryHooks::None {
                let plan_name = match self.delivery {
                    DeliveryHooks::Origin | DeliveryHooks::Account { .. } => "origin.plan",
                    DeliveryHooks::View | DeliveryHooks::None => "hello.plan",
                };
                let _ = writeln!(
                    out,
                    "  func prepareIbexCarrier() -> AnyObject? {{\n\
                     \x20   if let view = sessions.first, DeliveryHost.attached(to: view) != nil {{\n\
                     \x20     guard let pair = DeliveryHost.loadPlanAndAsset(attachedTo: view, planName: \"{plan_name}\", assetName: \"app.ibc\") else {{\n\
                     \x20       return (try? loadBundledPlan()).flatMap {{ IbexCarrierHost.loadBundled(plan: $0) }}\n\
                     \x20     }}\n\
                     \x20     let carrier = IbexCarrierHost(plan: pair.plan, ibc: pair.asset)\n\
                     \x20     if let host = DeliveryHost.attached(to: view) {{\n\
                     \x20       host.onDemoted = {{ [weak host, weak carrier] _ in\n\
                     \x20         guard let carrier else {{ return }}\n\
                     \x20         if let host, let recovered = try? host.openAssets([\"{plan_name}\", \"app.ibc\"]), let p = recovered[\"{plan_name}\"], let b = recovered[\"app.ibc\"] {{\n\
                     \x20           carrier.reload(plan: p, ibc: b)\n\
                     \x20         }} else {{\n\
                     \x20           carrier.close()\n\
                     \x20         }}\n\
                     \x20       }}\n\
                     \x20     }}\n\
                     \x20     return carrier\n\
                     \x20   }}\n\
                     \x20   return (try? loadBundledPlan()).flatMap {{ IbexCarrierHost.loadBundled(plan: $0) }}\n\
                     \x20 }}"
                );
            } else {
                out.push_str("  func prepareIbexCarrier() -> AnyObject? { (try? loadBundledPlan()).flatMap { IbexCarrierHost.loadBundled(plan: $0) } }\n");
            }
            out.push_str("  func closeIbexCarrier(_ carrier: AnyObject?) { (carrier as? IbexCarrierHost)?.close() }\n");
        } else {
            out.push_str("  @inline(__always) func prepareIbexCarrier() -> AnyObject? { nil }\n");
            out.push_str("  @inline(__always) func closeIbexCarrier(_ carrier: AnyObject?) {}\n");
        }
        if self.tabs_acceptance {
            out.push_str("  @inline(__always) func shouldAttachTransport() -> Bool { false }\n");
        } else {
            out.push_str("  @inline(__always) func shouldAttachTransport() -> Bool {\n");
            swift_sources! { out;
                self.resident => ["    if argument(\"--host-socket\") != nil { return false }\n"];
                self.list_acceptance => ["    if CommandLine.arguments.contains(\"--list-suite\") { return false }\n"];
                self.captured_input_acceptance => ["    if CommandLine.arguments.contains(\"--captured-inputs-suite\") { return false }\n"];
                self.notes_acceptance => ["    return !CommandLine.arguments.contains(\"--notes-suite\")\n"]
                    else "    return true\n";
            }
            out.push_str("  }\n");
        }
        if self.has_acceptance() {
            methods! { out;
                self.dialog_access_fixture, "runAcceptanceAfterAppear()" => r#"
    guard let session = sessions.first else { return }
    dialogAccessAudit("launch", [])
    presentUnrelatedAccessory(self, session)
  "#;
            }
            out.suite_hook("attachScreenAcceptanceSuites(in area: CGRect)", crate::build::selected([
                (self.vector_acceptance, r#"if CommandLine.arguments.contains("--vectors-suite"), let first = sessions.first { acceptanceChecks.append(VectorProductChecks(first)) }"#),
                (self.captured_input_acceptance, r#"if CommandLine.arguments.contains("--captured-inputs-suite") { Task { @MainActor in await capturedInputChecks(view, frame: area) } }"#),
            ]));
        }
        out.push_str("}\n");
        background::emit_hooks(
            out,
            &self.background_tasks,
            &self.activity_presses,
            self.background_calls,
            self.app_http,
        );
        if self.has_acceptance() {
            out.push_str("extension SceneDelegate {\n");
            out.suite_hook("configureAcceptanceWindow(_ window: UIWindow)", crate::build::selected([
                (self.scene_admission_acceptance, r#"if CommandLine.arguments.contains("--scene-admission") { window.tintColor = UIColor(red: 27.0 / 255, green: 110.0 / 255, blue: 71.0 / 255, alpha: 1) }"#),
                (self.canvas_acceptance, r#"if Bundle.main.url(forResource: "canvas-witness", withExtension: "json", subdirectory: "assets") != nil { window.overrideUserInterfaceStyle = .light }"#),
            ]));
            out.push_str("}\n");
        }
        if self.alerts {
            if self.apple_backdrop {
                out.push_str(include_str!("../../../backdrop/DialogBackdrop.swift"));
                out.push_str("@MainActor private func dialogStyle(_ snapshot: Snapshot, _ dialog: UInt32) -> UIUserInterfaceStyle {\n");
                if self.colour_scopes {
                    out.push_str(
                        "  var at = Int64(dialog)
  while let node = UInt32(exactly: at) {
    if let scope: ExactSceneColourScope = snapshot.row(node, .colourscope),
      let scheme = SceneScopeScheme(rawValue: scope.scheme), scheme != .inherit
    {
      return scheme == .dark ? .dark : .light
    }
    at = snapshot.parent(node)
  }
",
                    );
                }
                out.push_str("  return .unspecified\n}\n");
            }
            if self.alert_default {
                out.push_str(include_str!("../../../controls/AlertReturn.swift"));
            }
            if self.menu_commands {
                out.push_str("@MainActor func dialogMenuChanged(_: DialogHost) { if usesShortcutMenu { UIMenuSystem.main.setNeedsRebuild() } }\n");
            }
            out.push_str("extension DialogHost {\n");
            methods! { out, "@inline(__always) ";
                self.alert_default, "installDefault(_ part: ExactSceneDialogPart, _ action: UIAlertAction, on alert: UIAlertController)" => "if part.preferred != 0 { alert.setDefault(action) }";
                self.alerts_acceptance, "allowsRetiredAlertHandler() -> Bool" => r#"CommandLine.arguments.contains("--retired-alert-handler")"#, "false";
            }
            methods! { out;
                self.dialog_access_fixture, "auditDialogDetached(_ host: SessionView)";
                self.dialog_access_fixture, "auditDialogInnerCover(_ content: SceneContent)";
                self.dialog_access_fixture, "auditDialogFocus(_ phase: String, _ labels: [String])";
            }
            out.push_str("}\n");
        }
        if self.images {
            self.emit_image_loader(out);
        }
        if self.captured_clock {
            out.push_str(if self.frame_timers {
                include_str!("../../../swift/FrameWake.swift")
            } else {
                "struct FrameWake {\n  @inline(__always) func present(_: SessionView, _: UnsafeMutableRawPointer) {}\n  @inline(__always) func applied(_: () -> Void) {}\n  @inline(__always) func wakes(_: SessionView, _: WakeArm, leeway: Double) -> Bool { false }\n}\n"
            });
        }
        if self.clock {
            out.push_str("extension Wake {\n");
            let capture = self.captured_clock && self.captured_input_acceptance;
            if self.captured_clock {
                let intercept = capture || self.canvas_acceptance;
                methods! { out;
                    intercept, "interceptWake(_ host: SessionView, next: WakeArm) -> Bool" => r#"
    let canvasSeed = CommandLine.arguments.contains("--unscoped-canvas-wake")
    guard canvasSeed || CommandLine.arguments.contains("--relabel-wake"), let current = self.arm, current !== next else { return false }
    self.fire(host, current, now: canvasSeed ? max(current.due, hostNow()) : current.due)
    return true
  "#, "false";
                }
                methods! { out, "@inline(__always) ";
                    intercept, "allowsRetiredWakeDrain() -> Bool" => r#"CommandLine.arguments.contains("--retired-wake-drains")"#, "false";
                    capture, "clearInstalledWake()" => "installedHandler = nil";
                }
            } else {
                methods! { out, "@inline(__always) ";
                    self.canvas_acceptance, "allowsUnscopedCanvasWake() -> Bool" => r#"CommandLine.arguments.contains("--unscoped-canvas-wake")"#, "false";
                }
            }
            out.suite_hook(
                "recordInstalledWake(_ host: SessionView, _ handler: @escaping () -> Void)",
                crate::build::selected([
                    (capture, "installedHandler = handler"),
                    (
                        self.canvas_acceptance,
                        "host.canvasPixels.captureWake(handler)",
                    ),
                ]),
            );
            methods! { out, "@inline(__always) ";
                self.canvas_acceptance, "keepsCanvasClockOwnership() -> Bool" => r#"CommandLine.arguments.contains("--keep-canvas-clock-ownership")"#, "false";
            }
            out.push_str("}\n");
        }
        if self.observation && self.has_acceptance() {
            out.push_str("extension FrameObserver {\n");
            if self.scene_admission_acceptance {
                methods! { out, "@available(iOS 26, *) ";
                    self.material, "glassSpacing(_ effect: UIVisualEffect?) -> CGFloat?" => "(effect as? UIGlassContainerEffect)?.spacing", "nil";
                }
            }
            methods! { out;
                self.nested_paging_fixture, "readPagingFixture(_ controller: ScreenController) -> Bool" =>
                    "acceptanceObject(PagingWitness.self, create: PagingWitness.init).read(self, controller)", "false";
                self.scene_admission_acceptance, "readSceneAdmission(_ controller: ScreenController, _ name: String) -> Bool" =>
                    "acceptanceObject(SceneAdmissionObserver.self, create: SceneAdmissionObserver.init).read(self, controller, name)", "false";
                self.scene_admission_acceptance, "mergeSceneAdmissionObservation(into data: inout [String: Any], _ controller: ScreenController)" =>
                    "data.merge(acceptanceObject(SceneAdmissionObserver.self, create: SceneAdmissionObserver.init).observation(controller)) { kept, _ in kept }";
            }
            out.push_str("}\n");
        }
    }

    pub(super) fn emit_row_recycle_hooks(&self, out: &mut String) {
        methods! { out;
            self.row_recycle, "prepareRowRecycle(_ snapshot: Snapshot, _ revision: Revision, _ removed: [UInt32]) -> RowRecyclePlan";
            self.row_recycle, "detachRecycledViews(_ plan: RowRecyclePlan) -> RecycledViews";
            self.row_recycle, "adoptRecycledViews(_ recycled: RecycledViews)";
            self.row_recycle, "recycledPairedChildren(_ plan: RowRecyclePlan, _ snapshot: Snapshot) -> Set<UInt32>", "[]";
            self.row_recycle, "poolRemovedView(_ id: UInt32, _ view: UIView) -> Bool", "false";
            self.row_recycle, "takePooledView(_ type: UIView.Type) -> UIView?", "nil";
            self.row_recycle, "poolRemovedLayer(_ layer: CALayer)", "layer.removeFromSuperlayer()";
            self.row_recycle, "takePooledLayer() -> CALayer?", "nil";
        }
        if !self.row_recycle {
            return;
        }
        out.suite_hook(
            "resetRecycledAccess(_ id: UInt32, _ view: UIView)",
            crate::build::selected([
                (self.accessibility, "resetRecycledPresentation(id, view)"),
                (self.button_hints, "view.accessibilityHint = nil"),
                (self.access_options, "clearAccessOptions(view)"),
                (self.swipe_actions, "view.accessibilityCustomActions = nil"),
            ]),
        );
        let label = swift(self.typography, "PlainTypographyLabel", "PlatformLabel");
        writeln!(out, "  @inline(__always) func isPoolableView(_ vt: UIView.Type) -> Bool {{ vt == {label}.self || vt == PlatformBox.self || vt == PlatformControl.self }}").unwrap();
        methods! { out, "@inline(__always) ";
            self.colour_scopes, "canPoolLayer(_ layer: CALayer) -> Bool" =>
                "guard let s = layer as? ScopedPaintLayer else { return false }; s.traitOwner = nil; s.paintedTraits = nil; return true",
                "type(of: layer) == CALayer.self";
            self.appearance, "detachRecycledLayer(_ id: UInt32) -> CALayer?" => "layers.removeValue(forKey: id)", "nil";
            self.appearance, "adoptRecycledLayer(_ id: UInt32, _ layer: CALayer)" => "layers[id] = layer";
        }
        methods! { out;
            self.hover, "resetRecycledHover(_ view: UIView)";
            self.images, "resetRecycledImage(_ id: UInt32, _ view: UIView, next: UInt32)";
            self.test_identifiers, "adoptRecycledTestIdentifier(_ id: UInt32, _ view: UIView)";
            self.colour_scopes, "resetRecycledColourScope(_ id: UInt32, _ view: UIView)";
            self.button, "resetRecycledButton(_ view: UIView)";
            self.vectors, "resetRecycledVector(_ id: UInt32, _ view: UIView)";
            self.field, "resetRecycledInput(_ id: UInt32, _ view: UIView)";
        }
    }
}
