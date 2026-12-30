// apple/tool/src/build/host_hooks.rs
#include "ios-links.h"
#include "ios-hooks.h"
#include "../scene/scene.h"

static bool shortcuts(struct ios_links *h) {
    struct builder *out = &h->out;
    // A fullscreen route can present the keyboard in a separate window.
    bool covered = h->window_host && (h->menu_commands || h->undo_button || h->pad_buttons);
    TRY(ios_include(h, "keyboard/Shortcuts.swift"));
    if (h->menu_commands)
        TRY(ios_include(h, "system-bars/MenuCommands.swift"));
    if (h->undo_button)
        TRY(ios_include(h, "keyboard/UndoButton.swift"));
    if (h->pad_buttons) {
        TRY(ios_include(h, "keyboard/PadKeys.swift"));
        TRY(ios_include(h, "keyboard/PadButtons.swift"));
    }
    put_text(out, "private func shortcutBarItem(_ scene: Snapshot, _ id: UInt32) -> Bool { ");
    put_text(out, h->native_hints ? "scene.row(id, .chromeitem) as ExactSceneChromeItem? != nil" : "false");
    put_text(out, " }\n"
                  "private func shortcutMenuOnly(_ scene: Snapshot, _ id: UInt32) -> Bool { ");
    put_text(out, h->selection_actions ? "scene.isMenuOnly(id)" : "false");
    put_text(out, " }\n"
                  "extension ScreenController { fileprivate var shortcutWindow: UIWindow? { "
                  "viewIfLoaded?.window");
    if (covered)
        put_text(out, " ?? soleSession?.modals.presentedWindow");
    put_text(out, " } }\n"
                  "@MainActor private func shortcutEditor(_ host: SessionView) -> UITextInput? { ");
    if (!h->field)
        put_text(out, "nil");
    else if (covered)
        put_text(out, "KeyboardHost.firstResponder(in: host.window ?? host.modals.presentedWindow ?? "
                      "host) as? UITextInput");
    else
        put_text(out, "KeyboardHost.firstResponder(in: host.window ?? host) as? UITextInput");
    put_text(out, " }\n");
    return true;
}

static bool controls(struct ios_links *h) {
    struct builder *out = &h->out;
    ios_gesture_host_hooks(h);
    if (h->menu_commands)
        put_format(out, "private let menuDisplayNone: UInt32 = {}\n", DISPLAYNONE);
    if (h->surfaces)
        put_text(out, "@MainActor @inline(__always) func isSpokenSurface(_ view: SessionView, _ child: "
                      "UIView) -> Bool { (child as? SurfaceView)?.isSpoken == true }\n");
    if (h->moving_mounts)
        TRY(ios_include(h, "swift/MovingMounts.swift"));
    if (h->ordered_materials)
        TRY(ios_include(h, "glass/MaterialMounts.swift"));
    if (h->recycled_glass_groups)
        TRY(ios_include(h, "glass/GroupMounts.swift"));
    if (h->press_detail)
        TRY(ios_include(h, "press/PressDetail.swift"));
    else
        put_text(out, "extension SessionView { @objc func press(_ control: UIControl) { "
                      "controlPress(control, value: \"\") } }\n");
    if (h->shortcuts)
        TRY(shortcuts(h));
    if (h->icon_rows || h->icon_items)
        TRY(ios_include(h, "quick-actions/Launch.swift"));
    if (h->icon_items && !h->icon_rows)
        put_text(out, "@MainActor private func holdIconRow(_: ScreenController, _: "
                      "UIApplicationShortcutItem) {}\n"
                      "@MainActor private func pressIconRow(_: ScreenController, _: "
                      "UIApplicationShortcutItem) -> Bool { false }\n");
    if (h->icon_rows) {
        TRY(ios_include(h, "quick-actions/IconMenu.swift"));
        put_text(out, "@MainActor private func iconRowSymbol(_ host: SessionView, _ scene: Snapshot, _ "
                      "id: UInt32) -> String? { ");
        put_text(out, h->images ? "(scene.row(id, .imagesource) as ExactSceneImageSource?)?.kind == 2 ? "
                                  "host.currentImageSource(scene, id) : nil" : "nil");
        put_text(out, " }\n"
                      "@MainActor private func iconRowLink(_ host: SessionView, _ scene: Snapshot, _ id: "
                      "UInt32) -> String? { ");
        put_text(out, h->hrefs ? "(scene.row(id, .href) as ExactSceneHref?)?.external == 0 ? "
                                 "scene.hrefValue(id) : nil" : "nil");
        put_text(out, " }\n"
                      "@MainActor private func iconRowPage(_ host: SessionView, _ id: UInt32) -> Bool { ");
        put_text(out, h->window_host ? "host.entryByNode[id] != nil" : "false");
        put_text(out, " }\n");
    }
    if (h->menu_interactions || h->native_views || h->app_modules || h->worlds || h->resident)
        put_text(out, "@MainActor func hasMenuInteraction(_ view: UIView) -> Bool { "
                      "view.interactions.contains { $0 is UIContextMenuInteraction || $0 is "
                      "UIEditMenuInteraction } }\n");
    else
        put_text(out, "@MainActor @inline(__always) func hasMenuInteraction(_ view: UIView) -> Bool { "
                      "false }\n");
    if (h->colour_scopes) {
        put_text(out, "@MainActor @inline(__always) func routeScopeRoot(_ host: SessionView, _ visit: "
                      "UInt64) -> UIView? { ");
        put_text(out, h->window_host ? "host.controllers[visit]?.viewIfLoaded" : "nil");
        put_text(out, " }\n");
    }
    if (h->scene_content)
        put_format(out, "typealias SceneContentBase = {}\n",
                   h->hatches && !h->colour_scopes ? "HatchSceneContentBase" : "UIView");
    if (h->appearance && !h->colour_scopes)
        put_text(out, "extension SceneBox { @inline(__always) func refreshScopedPaint(after _: "
                      "UITraitCollection?) {} }\n");
    return true;
}

static void view_test(struct builder *out, const char *name, struct slice body) {
    put_format(out, "@inline(__always) func {}(_ view: UIView) -> Bool {{ {} }}\n",
               name, body.length ? body : TEXT("false"));
}

static bool view_types(struct ios_links *h) {
    struct builder *out = &h->out;
    if (h->test_identifiers) {
        view_test(out, "isSceneContentPublisher", h->scene_content ? TEXT("view is SceneContent") : TEXT(""));
        if (h->scroll_only_automation_seed) {
            put_text(out, "@available(iOS 17.0, *) extension UIView {\n"
                          "  func rootAutomationList(_ elements: [Any]) -> [Any] { "
                          "automationList(elements) }\n"
                          "}\n"
                          "@available(iOS 17.0, *) @MainActor @inline(__always) func "
                          "containerAutomationList(_ view: UIView, _ elements: [Any]) -> [Any] { "
                          "isSceneContentPublisher(view) ? view.automationList(elements) : elements }\n");
            if (h->scroll)
                TRY(ios_include(h, "swift/AutomationScroll.swift"));
            else
                put_text(out, "@available(iOS 17.0, *) extension UIView {\n"
                              "  @inline(__always) func automationList(_ elements: [Any]) -> [Any] { "
                              "elements }\n"
                              "}\n");
        } else {
            TRY(ios_include(h, "swift/AutomationList.swift"));
            if (h->scroll || h->native_views)
                TRY(ios_include(h, "native-views/AutomationOrder.swift"));
        }
    } else {
        TRY(ios_include(h, "swift/NoTestIdentifiers.swift"));
    }
    if (h->appearance) {
        view_test(out, "isSceneScrollSurface", h->scroll || h->notes_acceptance
                                                    ? TEXT("view is SceneScroll") : TEXT(""));
        struct slice_list tests = {};
        if (h->gestures) {
            PUSH(&tests, TEXT("$0 is ExactGestureBridge"));
            PUSH(&tests, TEXT("$0 is ExactReorderRecognizer"));
            PUSH(&tests, TEXT("$0 is ExactHeightDrag"));
        }
        if (h->transform)
            PUSH(&tests, TEXT("$0 is ScrollPolicyPan"));
        struct slice test = {};
        if (tests.count)
            test = format("view.gestureRecognizers?.contains(where: {{ {} }}) == true",
                          slice_join(tests, TEXT(" || ")));
        view_test(out, "hasGestureBridge", test);
    }
    bool keeps = h->development || ios_has_acceptance(h);
    put_format(out, "@inline(__always) func keepTurnRecords(_ session: UnsafeMutableRawPointer) {{ {} }}\n",
               keeps ? "exact_session_keep_turns(session)" : "");
    if (h->typography)
        put_text(out, "@MainActor @inline(__always) func clearAttributedForTypography(_ view: "
                      "SessionView, _ label: UILabel) { view.clearAttributedWithoutKernScan(label) }\n");
    if (h->typography && h->row_recycle)
        put_text(out, "@MainActor @inline(__always) func resetRecycledLabel(_ view: SessionView, _ "
                      "child: UIView) { view.resetRecycledTypography(child) }\n");
    if (h->typography && (h->button || h->field || h->select_control)) {
        struct slice_list tests = {};
        if (h->button || h->select_control)
            PUSH(&tests, TEXT("view is UIButton"));
        if (h->field)
            PUSH(&tests, TEXT("view is UITextField"));
        if (h->field && h->textarea)
            PUSH(&tests, TEXT("view is UITextView"));
        view_test(out, "drawsItsOwnText", slice_join(tests, TEXT(" || ")));
    }
    if (h->field && !h->field_selection)
        put_text(out, "struct TextAreaSelections { @inline(__always) func observe(_ area: TextInputView) "
                      "{} }\n");
    if (h->field && h->textarea)
        put_text(out, "@MainActor @inline(__always) func applyTextAreaGate(_ view: SessionView, _ child: "
                      "UIView, enabled: Bool, node: ExactSceneNode) { if let area = child as? "
                      "SceneTextArea { area.textInputApplyEnabled(enabled, editable: node.flags & "
                      "SceneFlag.editable != 0, readonly: node.flags & SceneFlag.fieldReadonly != 0) } }\n");
    return true;
}

// system_colours.rs. UIKit gives some distinct roles the same pair of colours.
static void background_colours(struct ios_links *h) {
    struct builder *out = &h->out;
    struct u64_slice_map pairs = {};
    EACH (role, h->background_colours) {
        if (!*role)
            continue;
        const struct color_role *row = metrics_role_of(*role - 1);
        struct slice name;
        if (row && slice_strip_suffix(row->ios, TEXT("Color"), &name) && !slice_starts(name, TEXT("@")))
            u64_slice_map_put(&pairs, (uint64_t)row->light << 32 | row->dark, name);
    }
    put_text(out, "func systemBackground(_ light: UInt32, _ dark: UInt32) -> UIColor? {\n"
                  "  switch (light, dark) {\n");
    EACH (pair, pairs)
        put_format(out, "  case (0x{:08x}, 0x{:08x}): return .{}\n", (uint32_t)(pair->key >> 32),
                   (uint32_t)pair->key, pair->value);
    put_text(out, "  default: return nil\n  }\n}\n");
}

static bool views(struct ios_links *h) {
    struct builder *out = &h->out;
    if (h->background_colours.count)
        background_colours(h);
    if (h->switch_control) {
        put_text(out, "extension SessionView { func switchAccent(_ snapshot: Snapshot, _ id: UInt32) "
                      "-> UIColor? { ");
        if (h->colour_scopes)
            put_text(out, "var at = Int64(id); while at >= 0 { if let scope: ExactSceneColourScope = "
                          "snapshot.row(UInt32(at), .colourscope), let accent = "
                          "SceneScopeAccent(rawValue: scope.accent), accent != .inherit { return accent "
                          "== .rgba ? packedControlColour(scope.light, scope.dark) : nil }; at = "
                          "snapshot.parent(at) }; return nil");
        else
            put_text(out, "nil");
        put_text(out, " } }\n");
    }
    if (h->vectors)
        put_text(out, "@MainActor @inline(__always) func isVectorViewHook(_ view: SessionView, _ child: "
                      "UIView) -> Bool { child is SceneVectorView }\n");
    if (h->tier2_text)
        put_text(out, "@MainActor @inline(__always) func isGlyphTextHook(_ view: SessionView, _ child: "
                      "UIView) -> Bool { child is GlyphTextView }\n");
    TRY(ios_media_hooks(h));
    struct slice_list contained = {};
    if (h->native_views)
        PUSH(&contained, TEXT("child is SceneNativeViewContainer"));
    if (h->reader)
        PUSH(&contained, TEXT("isReader(child)"));
    if (contained.count)
        put_format(out, "@MainActor @inline(__always) func isNativeViewHook(_ view: SessionView, "
                        "_ child: UIView) -> Bool {{ {} }}\n", slice_join(contained, TEXT(" || ")));
    if (h->header_default)
        TRY(ios_include(h, "confirmation/BarConfirmation.swift"));
    else
        put_text(out, "@MainActor @inline(__always) func applyBarConfirmation(_ item: UIBarButtonItem, _ "
                      "scene: Snapshot, _ id: UInt32) -> Bool { false }\n"
                      "@MainActor @inline(__always) func barRole(_ flags: UInt32) -> (item: "
                      "UIBarButtonItem.SystemItem, word: String)? { nil }\n");
    if (h->chrome_prominence)
        TRY(ios_include(h, "swift/ChromeProminence.swift"));
    else
        put_text(out, "@MainActor @inline(__always) func applyBarProminence(_ item: UIBarButtonItem, _ "
                      "scene: Snapshot, _ id: UInt32) {}\n");
    if (h->button && h->native_hints)
        put_text(out, "func sceneButtonFace(_ s: Snapshot, _ id: UInt32) -> ButtonFaceOverride? {\n"
                      "guard let r: ExactSceneButtonFace = s.row(id, .buttonface) else { return nil }\n"
                      "return ButtonFaceOverride(style: r.style, controlSize: r.control_size, "
                      "imagePlacement: r.image_placement, flags: r.flags, imagePadding: r.image_padding, "
                      "insetTop: r.inset_top, insetRight: r.inset_right, insetBottom: r.inset_bottom, "
                      "insetLeft: r.inset_left, cornerStyle: r.corner_style, cornerRadius: "
                      "r.corner_radius, textAlign: r.text_align, lineBreak: r.line_break, tintLight: "
                      "r.tint_light, tintDark: r.tint_dark)\n"
                      "}\n");
    if (h->material)
        put_text(out, "@MainActor @inline(__always) func materialFace(_ view: SessionView, _ id: UInt32) "
                      "{ view.syncMaterialFace(id) }\n"
                      "@MainActor @inline(__always) func materialMountTargetHook(_ view: SessionView, _ "
                      "child: UIView) -> UIView { view.materialMountTarget(for: child) }\n"
                      "@MainActor @inline(__always) func clipMaterialCornersHook(_ view: SessionView, _ "
                      "id: UInt32, _ layer: CALayer?) { view.clipMaterialCorners(id, layer) }\n"
                      "@MainActor @inline(__always) func retireMaterial(_ view: SessionView, _ id: "
                      "UInt32, _ child: UIView, keepingDisplay: Bool) { view.retireMaterialView(id, "
                      "child, keepingDisplay: keepingDisplay) }\n"
                      "@MainActor @inline(__always) func resetRecycledMaterial(_ view: SessionView, _ "
                      "id: UInt32, _ child: UIView) { view.resetRecycledMaterialView(id, child) }\n"
                      "@MainActor @inline(__always) func refreshMaterialAppearanceHook(_ view: "
                      "SessionView) { view.refreshMaterialAppearance() }\n"
                      "@MainActor @inline(__always) func closeMaterialHost(_ view: SessionView) { "
                      "view.detachMaterialHost() }\n");
    if (h->progressive_blur)
        put_text(out, "@MainActor @inline(__always) func progressiveBlurHook(_ view: UIVisualEffectView, "
                      "_ radius: Float?) { ProgressiveBlur.set(view, radius) }\n"
                      "@MainActor @inline(__always) func layoutProgressiveBlurHook(_ view: "
                      "UIVisualEffectView) { ProgressiveBlur.layout(view) }\n");
    if (h->box_shadow && !h->alpha_shadow)
        put_text(out, "struct AlphaShadow {\n"
                      "func update(_: [ShadowLayer]) {}\n"
                      "func mount(_: UIView?) -> Bool { false }\n"
                      "func paint(_: (CALayer, ShadowLayer) -> Void) {}\n"
                      "}\n");
    if (h->box_shadow)
        put_text(out, "@MainActor @inline(__always) func boxShadowFaceHook(_ view: SessionView, _ id: "
                      "UInt32) { view.syncBoxShadow(id) }\n"
                      "@MainActor @inline(__always) func mountBoxShadowHook(_ view: SessionView, _ id: "
                      "UInt32) { view.syncBoxShadow(id) }\n"
                      "@MainActor @inline(__always) func retireBoxShadowHook(_ view: SessionView, _ id: "
                      "UInt32) { view.retireBoxShadow(id) }\n"
                      "@MainActor @inline(__always) func resetRecycledBoxShadow(_ view: SessionView, _ "
                      "id: UInt32) { view.retireBoxShadow(id) }\n"
                      "@MainActor @inline(__always) func syncBoxShadowTransformHook(_ view: SessionView, "
                      "_ id: UInt32, _ transform: CATransform3D) { view.syncBoxShadowTransform(id, "
                      "transform) }\n"
                      "@MainActor @inline(__always) func refreshBoxShadowAppearanceHook(_ view: "
                      "SessionView) { view.refreshBoxShadowAppearance() }\n"
                      "@MainActor @inline(__always) func closeBoxShadowHost(_ view: SessionView) { "
                      "view.detachBoxShadowHost() }\n");
    if (h->transform) {
        ios_gesture_pan(h);
        put_text(out, "@MainActor @inline(__always) func applyTransformOnlyHook(_ view: SessionView, _ "
                      "revision: SceneRevision, _ tables: UInt64, _ whole: Bool) -> Bool { "
                      "view.tryApplyTransformOnly(revision, tables: tables, whole: whole) }\n"
                      "@MainActor @inline(__always) func applyTransformDeltaHook(_ view: SessionView, _ "
                      "revision: SceneRevision) { view.applyTransformDelta(revision) }\n"
                      "@MainActor @inline(__always) func cornerCurveHook(_ view: SessionView, _ id: "
                      "UInt32) -> CALayerCornerCurve { view.cornerCurve(id) }\n"
                      "@MainActor @inline(__always) func syncTransformHook(_ view: SessionView, _ id: "
                      "UInt32) { view.syncTransform(id) }\n"
                      "@MainActor @inline(__always) func retireTransformHook(_ view: SessionView, _ id: "
                      "UInt32) { view.retireTransform(id) }\n"
                      "@MainActor @inline(__always) func resetRecycledTransform(_ view: SessionView, _ "
                      "id: UInt32, _ child: UIView) { view.resetRecycledTransformView(id, child) }\n"
                      "@MainActor @inline(__always) func closeTransformHost(_ view: SessionView) { "
                      "view.detachTransformHost() }\n");
    }
    return ios_effect_hooks(h);
}

static bool tab_and_label_hooks(struct ios_links *h) {
    struct builder *out = &h->out;
    if (h->native_tab_bar && h->button_hints)
        put_text(out, "@MainActor @inline(__always)\n"
                      "func withTabHints(_ host: SessionView, _ scene: Snapshot, _ update: ((UInt32) -> "
                      "String?) -> Void) {\n"
                      "  update { host.controlHint($0, scene) }\n"
                      "}\n");
    if (h->remote_tab_icons)
        put_text(out, "@MainActor func tabShowsImage(_ host: SessionView, _ id: UInt32) -> Bool {\n"
                      "  (host.snapshot?.row(id, .covered) as ExactSceneCovered?)?.whole == 1\n"
                      "}\n");
    if (h->typography && h->middle_ellipsis)
        put_text(out, "@inline(__always) func cutsMiddle(_ overflow: UInt32) -> Bool { overflow == "
                      "SceneKernelTextOverflow.exactmiddle.rawValue }\n");
    if (h->native_tab_bar) {
        put_text(out, "@MainActor @inline(__always) func syncTabBarHostHook(_ view: SessionView) {\n"
                      "  view.syncTabBarHost()\n");
        if (h->page_grounds)
            put_text(out, "  view.updateViewportGround()\n");
        put_text(out, "}\n"
                      "@MainActor @inline(__always) func layoutTabBarHostHook(_ view: SessionView) { "
                      "view.layoutTabBarHost() }\n"
                      "@MainActor @inline(__always) func attachTabBarControllerHook(_ view: SessionView, "
                      "_ owner: UIViewController) { view.attachTabBarController(to: owner) }\n"
                      "@MainActor @inline(__always) func tabBarOwnsOutletHook(_ view: SessionView, _ "
                      "outlet: UInt32) -> Bool { view.tabBarOwnsOutlet(outlet) }\n"
                      "@MainActor @inline(__always) func mountTabBarAccessoryHook(_ view: SessionView, _ "
                      "id: UInt32, _ child: UIView, _ frame: CGRect, _ framing: Bool) -> Bool { "
                      "view.mountTabBarAccessory(id, child, frame, framing) }\n"
                      "@MainActor @inline(__always) func retireTabBarAccessoryHook(_ view: SessionView, "
                      "_ id: UInt32) { view.retireTabBarAccessory(id) }\n"
                      "@MainActor @inline(__always) func tabBarContentRectHook(_ view: SessionView) -> "
                      "CGRect? { view.tabBarContentRect() }\n"
                      "@MainActor @inline(__always) func appendTabBarAccessibility(_ view: SessionView, "
                      "_ base: [Any]) -> [Any] { base + view.tabBarAccessibleViews() }\n"
                      "@MainActor @inline(__always) func updateTabBarTestIdentifierHook(_ view: "
                      "SessionView, _ id: UInt32, _ identifier: String?) { "
                      "view.updateTabBarTestIdentifier(id, identifier) }\n"
                      "@MainActor @inline(__always) func closeTabBarHost(_ view: SessionView) { "
                      "view.detachTabBarHost() }\n");
    }
    if (h->custom_fonts) {
        put_text(out, "@MainActor @inline(__always) func prepareCustomFontsHook(_ view: SessionView) { "
                      "view.prepareCustomFontsHost() }\n"
                      "@MainActor @inline(__always) func resolveFontFamilyHook(_ view: SessionView, _ "
                      "id: UInt32, _ fallback: UIFont) -> UIFont { view.resolveSessionFontFamily(id, "
                      "fallback: fallback) }\n"
                      "@MainActor @inline(__always) func closeCustomFontsHook(_ view: SessionView) { "
                      "view.detachCustomFontsHost() }\n");
        if (h->text_styles)
            put_text(out, "@inline(__always) func resolveCustomMeasureFontHook(_ measurer: "
                          "StyledTextMeasurer, _ family: UInt32, _ size: CGFloat, _ weight: UInt32, _ "
                          "slant: UInt32) -> UIFont? { measurerCustomFontsHost(for: "
                          "measurer).resolveUIFont(family: family, size: size, weight: weight, slant: "
                          "slant) }\n");
        if (h->worker_engine)
            put_text(out, "@inline(__always) func resolveWorkerCustomFontHook(_ measurer: "
                          "WorkerCoreTextMeasurer, _ family: UInt32, _ size: CGFloat, _ weight: UInt32, "
                          "_ slant: UInt32) -> CTFont? { family >= 3 ? workerCustomFontsHost(for: "
                          "measurer).resolveCTFont(family: family, size: size, weight: weight, slant: "
                          "slant) : nil }\n");
    }
    if (h->worker_engine && h->typography) {
        if (h->font_lines)
            TRY(ios_include(h, "worker/NormalLine.swift"));
        if (h->line_room)
            TRY(ios_include(h, "worker/LineRoom.swift"));
        TRY(ios_include(h, "worker/PrewrapHints.swift"));
    }
    TRY(ios_viewport_hooks(h));
    if (h->images && h->row_recycle)
        put_text(out, "func rebalanceImagePriorities(_ view: SessionView) { "
                      "view.scheduleImagePriorityRebalance() }\n");
    if (h->images && h->row_recycle && h->image_companion)
        TRY(ios_include(h, "swift/ImageLookahead.swift"));
    if (h->images && h->appearance)
        put_text(out, "@MainActor @inline(__always) func notifyScrollRebalanceImages(_ view: "
                      "SessionView) { view.scheduleImagePriorityRebalance() }\n");
    if (h->images && !h->grouped_rows)
        put_text(out, "@inline(__always) func listSymbolConfiguration(_ snapshot: Snapshot, _ id: "
                      "UInt32) -> UIImage.SymbolConfiguration? { nil }\n");
    if (h->images && h->button) {
        TRY(ios_include(h, "image-pipeline/ButtonSymbol.swift"));
        put_text(out, "@MainActor @inline(__always) func buttonSymbolIdentityHook(_ view: SessionView, _ "
                      "button: SceneButton) -> (UInt32, UInt32, String)? { "
                      "view.buttonSymbolIdentity(button) }\n"
                      "@MainActor @inline(__always) func queueButtonFaceSizeHook(_ view: SessionView, _ "
                      "node: UInt32, _ generation: UInt32, _ source: String, _ size: CGSize?) { "
                      "view.reportButtonFaceSize(node, generation, source, size) }\n");
    }
    TRY(ios_image_hooks(h));
    return ios_row_raster_hooks(h);
}

static bool delivery_hooks(struct ios_links *h, bool shared) {
    struct builder *out = &h->out;
    if (h->delivery == IOS_DELIVERY_VIEW && !h->canvas && !h->resident && !h->worker_engine)
        TRY(ios_include(h, "delivery/swift/SessionCheck.swift"));
    if (h->delivery != IOS_DELIVERY_NONE && !shared)
        put_text(out, "func prepareScreenDeliveryPlan(_ screen: ScreenController) -> Data? {\n"
                      "  if DeliveryHost.attached(to: screen) == nil { "
                      "DeliveryHost.attach(DeliveryHost.launchBundled(), to: screen) }\n"
                      "  return DeliveryHost.loadPlan(attachedTo: screen)\n"
                      "}\n"
                      "func prepareDeliveryHost(_ view: SessionView) {\n"
                      "  if DeliveryHost.attached(to: view) != nil { return }\n"
                      "  if let screen = UIApplication.shared.connectedScenes.compactMap({ ($0 as? "
                      "UIWindowScene)?.keyWindow?.rootViewController as? ScreenController "
                      "}).first(where: { DeliveryHost.attached(to: $0) != nil }) {\n"
                      "    DeliveryHost.transfer(from: screen, to: view)\n"
                      "    return\n"
                      "  }\n"
                      "  DeliveryHost.attach(DeliveryHost.launchBundled(), to: view)\n"
                      "}\n"
                      "func loadDeliveryPlan(_ view: SessionView) -> Data? {\n"
                      "  DeliveryHost.loadPlan(attachedTo: view)\n"
                      "}\n"
                      "func closeDeliveryHost(_ view: SessionView) { DeliveryHost.detach(from: view) }\n");
    if (h->delivery == IOS_DELIVERY_ORIGIN)
        put_text(out, "func originDeliveryPlan(_ startup: OriginStartup) -> String? { "
                      "DeliveryHost.originPlanPath(attachedTo: startup) }\n"
                      "func transferOriginDelivery(_ startup: OriginStartup, to view: SessionView) { "
                      "DeliveryHost.transfer(from: startup, to: view) }\n"
                      "func closeOriginDelivery(_ startup: OriginStartup) { DeliveryHost.detach(from: "
                      "startup) }\n");
    if (h->delivery == IOS_DELIVERY_ACCOUNT)
        put_text(out, "func originDeliveryPlan(_ startup: NSObject) -> String? { "
                      "DeliveryHost.originPlanPath(attachedTo: startup, withScript: "
                      "Bundle.main.url(forResource: \"app\", withExtension: \"ibc\") != nil) }\n"
                      "func lendOriginDelivery(_ startup: NSObject, to view: SessionView) { "
                      "DeliveryHost.attach(DeliveryHost.attached(to: startup), to: view) }\n"
                      "func keepOriginDelivery(_ startup: NSObject, from view: SessionView) { "
                      "DeliveryHost.attach(nil, to: view) }\n"
                      "func closeOriginDelivery(_ startup: NSObject) { DeliveryHost.detach(from: "
                      "startup) }\n");
    if (h->delivery != IOS_DELIVERY_NONE && h->vectors)
        put_text(out, "func deliveryPlanFiles(_: DeliveryHost) -> [String] { [\"vectors.bin\"] }\n"
                      "func deliveredVectors(_ view: SessionView) -> Data? { "
                      "DeliveryHost.planFile(\"vectors.bin\", attachedTo: view) }\n");
    if (h->auth.some)
        put(out, h->auth.value);
    if (!h->header_search) {
        put_text(out, "@MainActor @inline(__always) func prepareHeaderSearch(_ host: SessionView, _ "
                      "scene: Snapshot, _ revision: Revision, _ changed: Bool, _ touched: inout "
                      "Set<UInt32>, _ gates: inout Set<UInt32>, _ geometry: inout [UInt32]) {}\n"
                      "@MainActor @inline(__always) func closeHeaderSearch(_ host: SessionView, _ id: "
                      "UInt32) -> Bool { false }\n"
                      "@MainActor @inline(__always) func applySearchGate(_ view: UIView, _ scene: "
                      "Snapshot, _ node: ExactSceneNode) {}\n"
                      "@MainActor @inline(__always) func searchToolbarItem(_ item: UINavigationItem) -> "
                      "UIBarButtonItem? { nil }\n"
                      "@MainActor @inline(__always) func nativeSearchField(_ view: UIView?) -> Bool { "
                      "false }\n"
                      "@MainActor @inline(__always) func preserveSearchFont(_ field: UITextField, _ "
                      "scene: Snapshot, _ id: UInt32) -> Bool { false }\n"
                      "@MainActor @inline(__always) func searchKeyboardDefaults(_ field: UITextField, _ "
                      "keyboard: inout UIKeyboardType, _ correction: inout UITextAutocorrectionType) {}\n"
                      "@MainActor @inline(__always) func searchFieldOwner(_ field: UITextField) -> "
                      "SessionView? { nil }\n");
    } else if (!h->owner.search_controls && !h->owner.reloadable) {
        put_text(out, "@inline(__always) func searchControlUpdate(_: Snapshot, _: Set<UInt32>, _: "
                      "Set<UInt32>) -> Bool { false }\n");
        put_text(out, "extension SearchEvents { @inline(__always) func syncSearchControls(_ host: "
                      "SessionView, _ bar: UISearchBar, _ scene: Snapshot) {} }\n");
    } else if (!h->select_control) {
        put_text(out, "extension SearchEvents { @inline(__always) func syncSearchScopes(_: SessionView, "
                      "_: UISearchBar, _: Snapshot, _: ExactSceneChromeItem?) {} }\n");
    }
    return ios_owner_hooks(h);
}

// native_views/calls.rs
static bool module_hooks(struct ios_links *h) {
    struct builder *out = &h->out;
    if (h->ibex_carrier && !h->app_http)
        put_text(out, "@inline(__always) func installIbexHTTP(_ worker: UnsafeMutableRawPointer) -> "
                      "UnsafeMutableRawPointer? { worker }\n");
    if (h->app_http && !h->app_upload)
        put_text(out, "@inline(__always) func installIbexUpload(_ worker: UnsafeMutableRawPointer) {}\n");
    if (h->app_http && !h->app_download)
        put_text(out, "@inline(__always) func installIbexDownload(_ worker: UnsafeMutableRawPointer) {}\n");
    if (h->app_upload || h->app_download)
        put_text(out, "func requestFiles() -> ExactAppFiles { ExactAppFiles(home: NSHomeDirectory(), "
                      "mac: nil) }\n");
    if (h->ibex_carrier)
        put_text(out, "func installIbexCarrier(_ screen: ScreenController, _ view: SessionView) { "
                      "IbexCarrierHost.attach(screen.prepareIbexCarrier() as? IbexCarrierHost, to: view) "
                      "}\n"
                      "func closeIbexCarrierHost(_ view: SessionView) { IbexCarrierHost.detach(from: "
                      "view) }\n");
    if (h->app_modules) {
        if (h->development)
            TRY(ios_include(h, "native-views/CallNotice.swift"));
        else
            put_text(out, "extension AppModuleHost { @inline(__always) func noteRefusal<C>(_: "
                          "UnsafeMutableRawPointer, _: C, _: String, _: Error, live: () -> Bool) {} }\n");
    }
    if (h->app_modules || h->native_views)
        put_text(out, "@MainActor func projectNativeNavigationItem(_ host: SessionView, _ controller: "
                      "UIViewController) {\n"
                      "AppModuleHost.attached(to: host)?.forEachModule { module in\n"
                      "(module as? ExactNavigationItemObserver)?.updateNavigationItem(for: controller)\n"
                      "}\n"
                      "}\n");
    if (h->native_views) {
        put_text(out, "@MainActor @inline(__always) func nativeViewType(_ view: SessionView) -> "
                      "UIView.Type? { SceneNativeViewContainer.self }\n"
                      "@MainActor func frameNewNativeView(_ host: SessionView, _ view: UIView, _ frame: "
                      "CGRect) -> Bool {\n"
                      "guard let box = view as? SceneNativeViewContainer, box.superview == nil else { "
                      "return false }\n"
                      "host.frameView(box, frame)\n"
                      "box.fitChild()\n"
                      "return true\n"
                      "}\n"
                      "@MainActor @inline(__always) func nativeViewFace(_ view: SessionView, _ id: "
                      "UInt32) {\n"
                      "do { try view.syncNativeViewFace(id) }\n"
                      "catch { view.refuse(String(describing: error)) }\n"
                      "}\n"
                      "@MainActor @inline(__always) func nativeViewAnimations(_ view: SessionView, _ "
                      "enabled: Bool) { AppModuleHost.attached(to: view)?.animatesUpdates = enabled && "
                      "UIView.inheritedAnimationDuration == 0 }\n"
                      "@MainActor @inline(__always) func clipNativeViewCornersHook(_ view: SessionView, "
                      "_ id: UInt32, _ layer: CALayer?) { view.clipNativeViewCorners(id, layer) }\n"
                      "@MainActor @inline(__always) func retireNativeView(_ view: SessionView, _ child: "
                      "UIView) { view.retireNativeViewChild(child) }\n"
                      "@MainActor @inline(__always) func disposeNativeViews(_ view: SessionView) { "
                      "view.disposeAllNativeViews() }\n"
                      "@MainActor @inline(__always) func resetRecycledNativeView(_ view: SessionView, _ "
                      "child: UIView) { view.resetRecycledNativeViewChild(child) }\n"
                      "@MainActor @inline(__always) func syncNativeAccessoryMaskHook(_: SessionView, _ "
                      "view: UIView, _ adopted: Bool) -> Bool { guard let box = view as? "
                      "SceneNativeViewContainer else { return false }; box.setAccessoryAdopted(adopted); "
                      "return true }\n");
        if (!h->app_modules)
            put_text(out, "@MainActor func completeModuleCommands(_ view: SessionView, _ accepted: Bool) "
                          "{ AppModuleHost.attached(to: view)?.applied(accepted) }\n");
    } else if (h->app_modules || h->hatches) {
        put_text(out, "@MainActor func disposeNativeViews(_ view: SessionView) { "
                      "AppModuleHost.detach(from: view) }\n");
    }
    if (h->hatches)
        put_text(out, "@MainActor @inline(__always) func beginHatchBorrow(_ v: SessionView) { "
                      "HatchHost.of(v).beginBorrow() }\n"
                      "@MainActor @inline(__always) func endHatchBorrow(_ v: SessionView) { "
                      "HatchHost.attached(to: v)?.endBorrow() }\n"
                      "@MainActor @inline(__always) func withHatchApply<R>(_ v: SessionView, _ body: () "
                      "throws -> R) rethrows -> R { try HatchHost.of(v).withApply(v, body) }\n"
                      "@MainActor @inline(__always) func hatchSessionAlive(_ v: SessionView, _ s: "
                      "UnsafeMutableRawPointer) -> Bool { v.session == s }\n"
                      "@MainActor @inline(__always) func hatchObserverAlive(_ v: SessionView, _ s: "
                      "UnsafeMutableRawPointer, _ snap: Snapshot, _ obs: CFRunLoopObserver?) -> Bool { "
                      "v.session == s && v.snapshot === snap && v.acknowledgement === obs }\n"
                      "@MainActor @inline(__always) func beginHatchDispose(_ v: SessionView) -> Bool { "
                      "HatchHost.of(v).beginDispose() }\n"
                      "@MainActor @inline(__always) func releaseHatchSession(_ v: SessionView, _ raw: "
                      "UnsafeMutableRawPointer) { HatchHost.of(v).releaseSession(raw) }\n"
                      "@MainActor @inline(__always) func finishHatchDispose(_ v: SessionView, _ tail: "
                      "@escaping (SessionView) -> Void) { HatchHost.of(v).finishDispose(v, tail) }\n"
                      "@MainActor @inline(__always) func hasActiveHatch(_ v: SessionView, _ child: "
                      "UIView) -> Bool { HatchHost.attached(to: v)?.isActive(child) ?? false }\n"
                      "@MainActor @inline(__always) func hatchBindingLost(_ v: SessionView, _ id: "
                      "UInt32, _ child: UIView) -> Bool { HatchHost.attached(to: v)?.isLost(v, id, "
                      "child) ?? false }\n"
                      "@MainActor @inline(__always) func hatchFace(_ v: SessionView, _ id: UInt32, "
                      "replacing: UIView? = nil) { HatchHost.of(v).face(v, id, replacing: replacing) }\n"
                      "@MainActor @inline(__always) func invalidateHatchFace(_ v: SessionView, _ id: "
                      "UInt32) { HatchHost.attached(to: v)?.invalidateFace(v, id) }\n"
                      "@MainActor @inline(__always) func retireHatch(_ v: SessionView, _ child: UIView) "
                      "{ HatchHost.attached(to: v)?.retire(v, child) }\n"
                      "@MainActor @inline(__always) func withHatchFrame(_ v: SessionView, _ id: UInt32, "
                      "_ child: UIView, _ resolved: CGRect, _ body: @escaping () -> Void) { "
                      "HatchHost.of(v).place(v, id, child, resolved, body) }\n"
                      "@MainActor @inline(__always) func hatchFrameChanged(_ v: SessionView, _ child: "
                      "UIView, _ resolved: CGRect) -> Bool { HatchHost.attached(to: "
                      "v)?.frameDiffers(child, resolved) ?? false }\n"
                      "@MainActor @inline(__always) func hatchesSelected(_: SessionView) -> Bool { true }\n"
                      "@MainActor @inline(__always) func scheduleHatchAppearanceRefresh(_ v: "
                      "SessionView) { HatchHost.of(v).armAppearance() }\n"
                      "@MainActor @inline(__always) func flushHatchAppearanceRefresh(_ v: SessionView) { "
                      "HatchHost.attached(to: v)?.flushAppearance(v) }\n"
                      "@MainActor @inline(__always) func refreshScopedHatches(_ v: SessionView, _ roots: "
                      "Set<UInt32>) { HatchHost.attached(to: v)?.refreshScoped(v, roots) }\n");
    if (h->app_modules && h->ibex_carrier)
        put_text(out, "\n"
                      "@MainActor func pumpIbexCarrier(_ view: SessionView) -> Bool {\n"
                      "  guard let session = view.session else { return false }\n"
                      "  for _ in 0..<2 {\n"
                      "    view.pumpAppModules()\n"
                      "    if let worker = IbexCarrierHost.attached(to: view), !worker.pump(session) {\n"
                      "      view.refuse(\"The app worker stopped. Reopen this screen.\")\n"
                      "      break\n"
                      "    }\n"
                      "  }\n"
                      "  return false\n"
                      "}\n");
    else if (h->app_modules)
        put_text(out, "@MainActor func pumpIbexCarrier(_ view: SessionView) -> Bool { "
                      "view.pumpAppModules(); return false }\n");
    else if (h->ibex_carrier)
        put_text(out, "\n"
                      "@MainActor func pumpIbexCarrier(_ view: SessionView) -> Bool {\n"
                      "  guard let session = view.session, let worker = IbexCarrierHost.attached(to: "
                      "view) else { return false }\n"
                      "  if !worker.pump(session) {\n"
                      "    view.refuse(\"The app worker stopped. Reopen this screen.\")\n"
                      "  }\n"
                      "  return false\n"
                      "}\n"
                      "extension SessionView {\n"
                      "  @inline(__always) func transferIbexImports(_: UnsafeMutableRawPointer?) -> Bool "
                      "{ false }\n"
                      "  @inline(__always) func dispatchIbexImports() {}\n"
                      "}\n");
    return true;
}

static void carrier_hooks(struct ios_links *h, bool shared) {
    struct builder *out = &h->out;
    if (!h->ibex_carrier) {
        put_text(out, "  @inline(__always) func prepareIbexCarrier() -> AnyObject? { nil }\n");
        put_text(out, "  @inline(__always) func closeIbexCarrier(_ carrier: AnyObject?) {}\n");
        return;
    }
    if (shared) {
        put_text(out, "  func prepareIbexCarrier() -> AnyObject? { "
                      "WindowDelivery.current()?.makeCarrier() }\n");
    } else if (h->delivery != IOS_DELIVERY_NONE) {
        const char *plan = h->delivery == IOS_DELIVERY_VIEW ? "hello.plan" : "origin.plan";
        put_format(out, "  func prepareIbexCarrier() -> AnyObject? {{\n"
                        "    if let view = sessions.first, DeliveryHost.attached(to: view) != nil {{\n"
                        "      guard let pair = DeliveryHost.loadPlanAndAsset(attachedTo: view, "
                        "planName: \"{}\", assetName: \"app.ibc\") else {{\n"
                        "        return (try? loadBundledPlan()).flatMap {{ "
                        "IbexCarrierHost.loadBundled(plan: $0) }}\n"
                        "      }}\n"
                        "      let carrier = IbexCarrierHost(plan: pair.plan, ibc: pair.asset)\n"
                        "      if let host = DeliveryHost.attached(to: view) {{\n"
                        "        host.onDemoted = {{ [weak host, weak carrier] _ in\n"
                        "          guard let carrier else {{ return }}\n"
                        "          if let host, let recovered = try? host.openAssets([\"{}\", \"app.ibc\"]), "
                        "let p = recovered[\"{}\"], let b = recovered[\"app.ibc\"] {{\n"
                        "            carrier.reload(plan: p, ibc: b)\n"
                        "          }} else {{\n"
                        "            carrier.close()\n"
                        "          }}\n"
                        "        }}\n"
                        "      }}\n"
                        "      return carrier\n"
                        "    }}\n"
                        "    return (try? loadBundledPlan()).flatMap {{ "
                        "IbexCarrierHost.loadBundled(plan: $0) }}\n"
                        "  }}\n",
                   plan, plan, plan);
    } else {
        put_text(out, "  func prepareIbexCarrier() -> AnyObject? { (try? loadBundledPlan()).flatMap { "
                      "IbexCarrierHost.loadBundled(plan: $0) } }\n");
    }
    put_text(out, "  func closeIbexCarrier(_ carrier: AnyObject?) { (carrier as? "
                  "IbexCarrierHost)?.close() }\n");
}

static bool screen_hooks(struct ios_links *h) {
    struct builder *out = &h->out;
    bool shared = h->window_host && h->in_app_abi && h->delivery == IOS_DELIVERY_VIEW;
    TRY(delivery_hooks(h, shared));
    TRY(module_hooks(h));
    if (h->window_host && h->in_app_abi)
        TRY(ios_app_hooks(h, shared, h->ibex_carrier));
    put_text(out, "extension ScreenController {\n");
    carrier_hooks(h, shared);
    if (h->tabs_acceptance) {
        put_text(out, "  @inline(__always) func shouldAttachTransport() -> Bool { false }\n");
    } else {
        put_text(out, "  @inline(__always) func shouldAttachTransport() -> Bool {\n");
        if (h->resident)
            put_text(out, "    if argument(\"--host-socket\") != nil { return false }\n");
        if (h->list_acceptance)
            put_text(out, "    if CommandLine.arguments.contains(\"--list-suite\") { return false }\n");
        if (h->captured_input_acceptance)
            put_text(out, "    if CommandLine.arguments.contains(\"--captured-inputs-suite\") { return "
                          "false }\n");
        if (h->notes_acceptance)
            put_text(out, "    return !CommandLine.arguments.contains(\"--notes-suite\")\n");
        else
            put_text(out, "    return true\n");
        put_text(out, "  }\n");
    }
    if (ios_has_acceptance(h)) {
        if (h->dialog_access_fixture)
            ios_method(h, "", "runAcceptanceAfterAppear()",
                       "\n"
                       "    guard let session = sessions.first else { return }\n"
                       "    dialogAccessAudit(\"launch\", [])\n"
                       "    presentUnrelatedAccessory(self, session)\n"
                       "  ");
        else
            ios_fallback(h, "runAcceptanceAfterAppear()", "");
        struct slice_list lines = {};
        if (h->vector_acceptance)
            PUSH(&lines, TEXT("if CommandLine.arguments.contains(\"--vectors-suite\"), let first = "
                              "sessions.first { acceptanceChecks.append(VectorProductChecks(first)) }"));
        if (h->captured_input_acceptance)
            PUSH(&lines, TEXT("if CommandLine.arguments.contains(\"--captured-inputs-suite\") { Task { "
                              "@MainActor in await capturedInputChecks(view, frame: area) } }"));
        ios_suite_hook(h, "attachScreenAcceptanceSuites(in area: CGRect)", lines);
    }
    put_text(out, "}\n");
    TRY(ios_background_hooks(h));
    if (ios_has_acceptance(h)) {
        put_text(out, "extension SceneDelegate {\n");
        struct slice_list lines = {};
        if (h->scene_admission_acceptance)
            PUSH(&lines, TEXT("if CommandLine.arguments.contains(\"--scene-admission\") { window.tintColor "
                              "= UIColor(red: 27.0 / 255, green: 110.0 / 255, blue: 71.0 / 255, "
                              "alpha: 1) }"));
        if (h->canvas_acceptance)
            PUSH(&lines, TEXT("if Bundle.main.url(forResource: \"canvas-witness\", withExtension: \"json\", "
                              "subdirectory: \"assets\") != nil { window.overrideUserInterfaceStyle = "
                              ".light }"));
        ios_suite_hook(h, "configureAcceptanceWindow(_ window: UIWindow)", lines);
        put_text(out, "}\n");
    }
    return true;
}

static bool alerts(struct ios_links *h) {
    struct builder *out = &h->out;
    if (h->alert_default)
        TRY(ios_include(h, "controls/AlertReturn.swift"));
    if (h->menu_commands)
        put_text(out, "@MainActor func dialogMenuChanged(_: DialogHost) { if usesShortcutMenu { "
                      "UIMenuSystem.main.setNeedsRebuild() } }\n");
    put_text(out, "extension DialogHost {\n");
    ios_fallback(h, "installDefault(_ part: ExactSceneDialogPart, _ action: UIAlertAction, on alert: "
                    "UIAlertController)",
                 h->alert_default ? "if part.preferred != 0 { alert.setDefault(action) }" : "");
    ios_fallback(h, "allowsRetiredAlertHandler() -> Bool",
                 h->alerts_acceptance ? "CommandLine.arguments.contains(\"--retired-alert-handler\")"
                                      : "false");
    if (!h->dialog_access_fixture) {
        ios_fallback(h, "auditDialogDetached(_ host: SessionView)", "");
        ios_fallback(h, "auditDialogInnerCover(_ content: SceneContent)", "");
        ios_fallback(h, "auditDialogFocus(_ phase: String, _ labels: [String])", "");
    }
    put_text(out, "}\n");
    return true;
}

static bool wake_hooks(struct ios_links *h) {
    struct builder *out = &h->out;
    if (h->captured_clock) {
        if (h->frame_timers)
            TRY(ios_include(h, "swift/FrameWake.swift"));
        else
            put_text(out, "struct FrameWake {\n"
                          "  @inline(__always) func present(_: SessionView, _: UnsafeMutableRawPointer) "
                          "{}\n"
                          "  @inline(__always) func wakes(_: SessionView, _: WakeArm, leeway: Double) -> "
                          "Bool { false }\n"
                          "}\n");
    }
    if (!h->clock)
        return true;
    put_text(out, "extension Wake {\n");
    bool capture = h->captured_clock && h->captured_input_acceptance;
    if (h->captured_clock) {
        bool intercept = capture || h->canvas_acceptance;
        const char *signature = "interceptWake(_ host: SessionView, next: WakeArm) -> Bool";
        if (intercept)
            ios_method(h, "", signature,
                       "\n"
                       "    let canvasSeed = CommandLine.arguments.contains(\"--unscoped-canvas-wake\")\n"
                       "    guard canvasSeed || CommandLine.arguments.contains(\"--relabel-wake\"), let "
                       "current = self.arm, current !== next else { return false }\n"
                       "    self.fire(host, current, now: canvasSeed ? max(current.due, hostNow()) : "
                       "current.due)\n"
                       "    return true\n"
                       "  ");
        else
            ios_fallback(h, signature, "false");
        ios_fallback(h, "allowsRetiredWakeDrain() -> Bool",
                     intercept ? "CommandLine.arguments.contains(\"--retired-wake-drains\")" : "false");
        ios_fallback(h, "clearInstalledWake()", capture ? "installedHandler = nil" : "");
    } else {
        ios_fallback(h, "allowsUnscopedCanvasWake() -> Bool",
                     h->canvas_acceptance ? "CommandLine.arguments.contains(\"--unscoped-canvas-wake\")"
                                          : "false");
    }
    struct slice_list lines = {};
    if (capture)
        PUSH(&lines, TEXT("installedHandler = handler"));
    if (h->canvas_acceptance)
        PUSH(&lines, TEXT("host.canvasPixels.captureWake(handler)"));
    ios_suite_hook(h, "recordInstalledWake(_ host: SessionView, _ handler: @escaping () -> Void)", lines);
    ios_fallback(h, "keepsCanvasClockOwnership() -> Bool",
                 h->canvas_acceptance ? "CommandLine.arguments.contains(\"--keep-canvas-clock-ownership\")"
                                      : "false");
    put_text(out, "}\n");
    return true;
}

static void observer_hooks(struct ios_links *h) {
    put_text(&h->out, "extension FrameObserver {\n");
    if (h->scene_admission_acceptance) {
        const char *signature = "glassSpacing(_ effect: UIVisualEffect?) -> CGFloat?";
        if (h->material)
            ios_method(h, "@available(iOS 26, *) ", signature,
                       "(effect as? UIGlassContainerEffect)?.spacing");
        else
            ios_fallback(h, signature, "nil");
    }
    const char *paging = "readPagingFixture(_ controller: ScreenController) -> Bool";
    if (h->nested_paging_fixture)
        ios_method(h, "", paging, "acceptanceObject(PagingWitness.self, create: "
                                  "PagingWitness.init).read(self, controller)");
    else
        ios_fallback(h, paging, "false");
    const char *read = "readSceneAdmission(_ controller: ScreenController, _ name: String) -> Bool";
    const char *merge = "mergeSceneAdmissionObservation(into data: inout [String: Any], _ controller: "
                        "ScreenController)";
    if (h->scene_admission_acceptance) {
        ios_method(h, "", read, "acceptanceObject(SceneAdmissionObserver.self, create: "
                                "SceneAdmissionObserver.init).read(self, controller, name)");
        ios_method(h, "", merge, "data.merge(acceptanceObject(SceneAdmissionObserver.self, create: "
                                 "SceneAdmissionObserver.init).observation(controller)) { kept, _ in kept }");
    } else {
        ios_fallback(h, read, "false");
        ios_fallback(h, merge, "");
    }
    put_text(&h->out, "}\n");
}

bool ios_host_hooks(struct ios_links *h) {
    TRY(controls(h));
    TRY(view_types(h));
    TRY(ios_route_hooks(h));
    TRY(ios_control_hooks(h));
    TRY(views(h));
    TRY(tab_and_label_hooks(h));
    TRY(screen_hooks(h));
    if (h->alerts)
        TRY(alerts(h));
    if (h->images)
        TRY(ios_image_loader(h));
    TRY(wake_hooks(h));
    if (h->observation && ios_has_acceptance(h))
        observer_hooks(h);
    return true;
}
