// apple/tool/src/build/swift_hooks.rs and control_hooks.rs
#include "ios-links.h"

static void input_hints(struct ios_links *h) {
    struct builder *out = &h->out;
    put_text(out,
        "  func applyTextInputHints(_ id: UInt32, _ input: TextInputView) -> Bool {\n"
        "    guard let snapshot, let r: ExactSceneFieldHints = snapshot.row(id, .fieldhints) else { return false }\n");
    if (h->field_selection)
        put_text(out,
            "    if let field = input as? UITextField {\n"
            "      let observer = r.editor_events & 1 == 0 ? nil : textAreaSelections\n"
            "      objc_setAssociatedObject(field, TextAreaSelections.key, observer, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)\n"
            "    }\n");
    put_text(out,
        "    let value = stringBytes { count in exact_snapshot_side_text(snapshot.raw, SceneTable.fieldhints.rawValue, UInt64(id), count) }\n"
        "    let colour = r.coloured != 0 ? packedControlColour(r.light, r.dark) : nil\n"
        "    input.textInputSetPlaceholder(value, colour: colour)\n"
        "    var keyboard = field_keyboard(r.keyboard)\n"
        "    var correction: UITextAutocorrectionType = r.correction_off != 0 ? .no : .default\n"
        "    if let field = input as? UITextField { searchKeyboardDefaults(field, &keyboard, &correction) }\n");
    if (h->smart_typing)
        put_text(out, "    let typing = applySmartTyping(input, r.secure != 0 ? 3 : r.substitutions_off)\n");
    if (h->writing_suggestions)
        put_text(out, "    let writing = applyWritingSuggestions(input, r.secure != 0 || r.substitutions_off & 8 != 0)\n");
    put_text(out,
        "    return input.textInputApplyTraits(\n"
        "      field_capitalization(r.capitalization),\n"
        "      r.keyboard == 1 ? UIView(frame: .zero) : nil, keyboard,\n"
        "      field_returnkey(r.returnkey), fieldContent(r.content),\n"
        "      correction, r.spelling_off != 0 ? .no : .default,\n"
        "      r.secure != 0)");
    if (h->smart_typing)
        put_text(out, " || typing");
    if (h->writing_suggestions)
        put_text(out, " || writing");
    put_text(out, "\n  }\n");
    if (h->smart_typing)
        put_text(out,
            "  private func applySmartTyping(_ input: TextInputView, _ off: UInt32) -> Bool {\n"
            "    let quotes: UITextSmartQuotesType = off & 1 == 0 ? .default : .no\n"
            "    let dashes: UITextSmartDashesType = off & 2 == 0 ? .default : .no\n"
            "    guard input.smartQuotesType != quotes || input.smartDashesType != dashes else { return false }\n"
            "    if let field = input as? UITextField {\n"
            "      (field.smartQuotesType, field.smartDashesType) = (quotes, dashes)\n"
            "    } else if let area = input as? UITextView {\n"
            "      (area.smartQuotesType, area.smartDashesType) = (quotes, dashes)\n"
            "    }\n"
            "    return input.isFirstResponder\n"
            "  }\n");
    if (h->writing_suggestions)
        put_text(out,
            "  private func applyWritingSuggestions(_ input: TextInputView, _ off: Bool) -> Bool {\n"
            "    guard #available(iOS 17.0, *), (input.inlinePredictionType == .no) != off else { return false }\n"
            "    let predictions: UITextInlinePredictionType = off ? .no : .default\n"
            "    if let field = input as? UITextField {\n"
            "      field.inlinePredictionType = predictions\n"
            "      if #available(iOS 18.0, *) { field.writingToolsBehavior = off ? .none : .default }\n"
            "    } else if let area = input as? UITextView {\n"
            "      area.inlinePredictionType = predictions\n"
            "      if #available(iOS 18.0, *) { area.writingToolsBehavior = off ? .none : .default }\n"
            "    }\n"
            "    return input.isFirstResponder\n"
            "  }\n");
}

static void fields(struct ios_links *h) {
    struct builder *out = &h->out;
    if (!h->spaced_fields)
        ios_fallback(h, "applyFieldSpacing(_ field: UITextField, _ id: UInt32)", "");
    const char *field = h->paste ? "PasteField" : h->padded_fields ? "InsetTextField"
                        : h->field_length ? "LimitedTextField" : "UITextField";
    put_format(out, "  typealias PlatformTextField = {}\n", field);
    if (!h->padded_fields) {
        ios_fallback(h, "applyFieldInsets(_ field: UITextField, _ id: UInt32)", "");
        ios_fallback(h, "fieldContentInsets(_ id: UInt32) -> UIEdgeInsets", ".zero");
    }
    bool listens = h->field_input || h->development || h->navigation_acceptance || h->captured_input_acceptance;
    ios_fallback(h, "listensToFieldEdits() -> Bool", listens ? "true" : "false");
    const char *delivery = "";
    if (h->field_input || h->captured_input_acceptance)
        delivery = h->captured_shown || h->canvas_field_events
            ? "\n    guard let shown = snapshot?.shown(target) else { settleFields(); return }\n"
              "    deliverText(shown, delivered, capture: capture)\n  "
            : "\n    var target = target\n"
              "    let bytes = Array(delivered.utf8)\n"
              "    let queued = bytes.withUnsafeBufferPointer { exact_session_text(session, &target, $0.baseAddress, $0.count) }\n"
              "    if !queued { refuse(sessionError()) }\n"
              "    runPosted(activation: true)\n  ";
    ios_fallback(h, "deliverFieldInput(_ session: UnsafeMutableRawPointer, _ target: ExactSceneTarget, _ delivered: String, _ capture: FieldCapture)", delivery);
    if (h->field_keys && !h->key_releases)
        ios_method(h, "", "clearTextInputHeldKeys(_ id: UInt32)", "heldKeys = heldKeys.filter { $0.value.node != id }");
    if (h->development) {
        ios_method(h, "", "clearTextInputPrivateCapture(_ id: UInt32)", "privateFieldCaptures.remove(id)");
        ios_method(h, "", "recordTextInputSink(_ target: ExactSceneTarget)",
                   h->resident ? "textSink?(target); hostWitness.delivered()" : "textSink?(target)");
    }
    if (h->native_hints)
        input_hints(h);
    if (h->text_styles)
        ios_method(h, "", "textInputAlignmentFor(_ id: UInt32) -> NSTextAlignment?",
                   "textStyle(id).map { $0.alignment == 0 ? .natural : textAlignment($0.alignment - 1) } ?? .natural");
    if (h->typography)
        ios_method(h, "", "applyTextInputDirection(_ id: UInt32, _ input: TextInputView)",
                   "\n    switch writingDirection(id) {\n"
                   "    case .rightToLeft: input.semanticContentAttribute = .forceRightToLeft\n"
                   "    case .leftToRight: input.semanticContentAttribute = .forceLeftToRight\n"
                   "    default: input.semanticContentAttribute = .unspecified\n"
                   "    }\n  ");
}

static void optional(struct ios_links *h, bool selected, const char *signature, const char *body,
                     const char *fallback) {
    if (selected)
        ios_method(h, "", signature, body);
    else
        ios_fallback(h, signature, fallback);
}

static void hints(struct ios_links *h) {
    optional(h, h->button_hints, "controlHint(_ id: UInt32, _ scene: Snapshot) -> String?",
             h->access_options ? "accessAdvice(scene, id).hint"
               : "\n    let hint = stringBytes { exact_snapshot_side_text(scene.raw, SceneTable.advisorytitle.rawValue, UInt64(id), $0) }\n"
                 "    return hint.isEmpty ? nil : hint\n  ", "nil");
    optional(h, h->button_hints, "applyControlHint(_ view: NSObject, _ node: ExactSceneNode, _ scene: Snapshot)",
             h->access_options ? "applyAccessAdvice(view, node, scene)"
               : "\n    if node.kind != SceneKind.nativeview.rawValue {\n"
                 "      view.accessibilityHint = controlHint(node.node, scene)\n"
                 "    }\n  ", "");
    optional(h, h->accessibility && h->button_hints, "applyViewlessHint(_ node: ExactSceneNode, _ scene: Snapshot)",
             "\n    if let element = accessObjects[node.node]?.1 { applyControlHint(element, node, scene) }\n  ", "");
}

bool ios_feature_hooks(struct ios_links *h) {
    if (!h->vectors) {
        ios_fallback(h, "loadVectorsIfNeeded() throws", "");
        ios_fallback(h, "vectorFace(_ id: UInt32)", "");
    }
    struct builder vectors = {};
    if (h->vectors) {
        put_text(&vectors, "\n    touched.formUnion(vectorRoots(revision.vectors.map { $0.node }))\n");
        if (h->vector_loops)
            put_text(&vectors, "    touched.formUnion(vectorRoots(revision.nodes.filter { $0.kind == SceneKind.svgpart.rawValue }.map { $0.node }))\n");
        if (h->vector_acceptance)
            put_text(&vectors, "    if seeded(\"vector-extra-work\") { touched.formUnion(vectorRoots(snapshot.all)) }\n");
        put_text(&vectors, "  ");
    }
    ios_fallback(h, "addVectorTouched(_ touched: inout Set<UInt32>, _ revision: Revision, _ snapshot: Snapshot)",
                 slice_c(built(&vectors)));
    if (!h->vector_acceptance)
        ios_fallback(h, "vectorAccessibilitySeed(_ view: UIView)", "");
    if (!h->hrefs) {
        ios_fallback(h, "hrefFace(_ id: UInt32)", "");
        ios_method(h, "@inline(__always) @discardableResult ", "followHref(_ id: UInt32) -> Bool", "false");
    }
    if (!h->images) {
        ios_fallback(h, "imageFace(_ id: UInt32)", "");
        ios_fallback(h, "refreshImages()", "");
    }
    if (!h->hover)
        ios_fallback(h, "updateHover(_ view: UIView, _ node: ExactSceneNode)", "");
    if (!h->visual_effects)
        ios_fallback(h, "applyNativeAppearances(_ touched: Set<UInt32>, _ gates: Set<UInt32>)", "");
    struct builder menu = {};
    if (h->menu_commands)
        put_text(&menu, "updatePlacedCommands(self, revision, whole || rootsChanged || !reordered.isEmpty || !generations.isEmpty)");
    else if (h->shortcuts)
        put_text(&menu, "if whole || !generations.isEmpty || revision.tableMask & (1 << SceneTable.shortcut.rawValue) != 0, usesShortcutMenu { UIMenuSystem.main.setNeedsRebuild() }");
    if (h->icon_rows)
        put_text(&menu, "\n    updateIconMenu(self, revision, whole)\n ");
    optional(h, h->shortcuts || h->icon_rows,
             "updateShortcutMenu(_ revision: Revision, _ whole: Bool, _ generations: [UInt32], _ rootsChanged: Bool, _ reordered: [UInt32])",
             slice_c(built(&menu)), "");
    if (!h->document_head) {
        ios_fallback(h, "presentDocumentTitle()", "");
        ios_fallback(h, "updateDocumentTitle(contextChanged: Bool, revision: Revision)", "");
    }
    if (!h->accessibility) {
        ios_fallback(h, "presentAccess(_ view: UIView, _ id: UInt32, inert: @autoclosure () -> Bool? = nil)", "");
        ios_fallback(h, "retireAccess(_ id: UInt32)", "");
    }
    hints(h);
    if (!h->accessibility)
        ios_fallback(h, "announceModal()", "");
    TRY(ios_session_hooks(h));
    ios_fallback(h, "viewShapeFlags() -> UInt32",
                 h->hover ? "SceneFlag.pressable | SceneFlag.scrolls | SceneFlag.nativeHover | SceneFlag.fieldMultiline"
                          : "SceneFlag.pressable | SceneFlag.scrolls | SceneFlag.fieldMultiline");
    TRY(ios_row_recycle_hooks(h));
    if (!h->scroll || !h->viewport) {
        ios_fallback(h, "locateScrollInset(_ id: UInt32, under parent: UIView)", "");
        ios_fallback(h, "rememberFloatingSearch(_ field: UITextField)", "");
    }
    if (!h->scene_admission_acceptance || !h->viewport)
        ios_fallback(h, "captureViewportFrame(_ revision: UInt64)", "");
    if (h->field_keys && !h->key_releases) {
        ios_fallback(h, "releaseKey(_ node: UInt32, _ generation: UInt32, _ record: @autoclosure () -> String)", "");
        put_text(&h->out, "  @inline(__always) static func releaseKeysWhenInactive(_ window: KeyWindow) -> NSObjectProtocol? { nil }\n");
    }
    if (h->field)
        fields(h);
    ios_fallback(h, "hasSduiBridge() -> Bool", h->sdui ? "true" : "false");
    ios_fallback(h, "attachSduiBridgeIfSelected(_ sessionId: UInt64, _ envelopeDigest: UInt64) -> ExactSduiHostRef",
                 h->sdui ? "\n    ExactSduiSessionBridge(sessionId: sessionId, envelopeDigest: envelopeDigest, viewportHeight: bounds.height)\n  " : "");
    return true;
}

#define IOS_SUITES(X) \
    X(tabs_acceptance, "tabs", "TabChecks") \
    X(navigation_acceptance, "navigation", "NavigationChecks") \
    X(appearance_acceptance, "appearance", "AppearanceChecks") \
    X(alerts_acceptance, "alerts", "AlertChecks") \
    X(decoration_checks, "decorations", "DecorationChecks") \
    X(atom_checks, "atoms", "AtomChecks") \
    X(field_atom_checks, "field-atoms", "FieldAtomChecks") \
    X(atom_press_checks, "press-atoms", "AtomPressChecks") \
    X(run_checks, "runs", "RunChecks") \
    X(fit_checks, "fitting", "FitChecks") \
    X(leaving_checks, "leaving", "LeavingChecks") \
    X(language_checks, "languages", "LanguageChecks") \
    X(selected_run_checks, "selected-runs", "SelectedRunChecks") \
    X(measured_checks, "measured", "MeasuredChecks") \
    X(fields_acceptance, "fields", "FieldChecks") \
    X(image_acceptance, "image", "ImageProductChecks") \
    X(list_acceptance, "list", "ListChecks") \
    X(image_accessibility_acceptance, "image-accessibility", "MixedChecks") \
    X(accessibility_acceptance, "accessibility", "AccessibilityChecks") \
    X(window_split_acceptance, "window-split", "WindowSplitChecks")

bool ios_has_acceptance(const struct ios_links *h) {
#define SELECTED(flag, name, type) h->flag ||
    return IOS_SUITES(SELECTED) h->vector_acceptance || h->scene_admission_acceptance
           || h->canvas_acceptance || h->captured_input_acceptance || h->nested_paging_fixture
           || h->dialog_access_fixture || h->nav_pop_acceptance || h->native_callback_acceptance;
#undef SELECTED
}

void ios_acceptance_hooks(struct ios_links *h) {
    struct slice_list suites = {};
#define ADD_SUITE(flag, name, type) \
    if (h->flag) \
        PUSH(&suites, TEXT("if acceptanceSuite(" type ".self) == nil && CommandLine.arguments.contains(\"--" \
                           name "-suite\") { acceptanceSuites.append(" type "(self)) }"));
    IOS_SUITES(ADD_SUITE)
#undef ADD_SUITE
    ios_suite_hook(h, "attachAcceptanceSuites()", suites);
    bool any = ios_has_acceptance(h);
    if (!h->development && (any || h->simulator_nav_walk))
        put_text(&h->out, "  @inline(__always) func seeded(_ name: String) -> Bool { false }\n"
                          "  @inline(__always) var seed: String { \"\" }\n"
                          "  @inline(__always) var seedOverride: String? { get { nil } set {} }\n");
    ios_fallback(h, "allowZeroScrollSeed() -> Bool",
                 h->navigation_acceptance && h->development ? "seeded(\"chrome-zero-scroll\")" : "false");
    optional(h, h->navigation_acceptance, "notifyLateScrollFrame()",
             "acceptanceSuite(NavigationChecks.self)?.captureFirstLateScrollFrame()", "");
    optional(h, h->navigation_acceptance, "notifyExternalHrefCompleted(_ destination: String, _ opened: Bool)",
             "acceptanceSuite(NavigationChecks.self)?.externalCompleted(destination, opened)", "");
    optional(h, h->list_acceptance, "listPostsClose() -> Bool",
             "acceptanceSuite(ListChecks.self)?.postsClose == true", "false");
    optional(h, h->list_acceptance, "recordListCloseWake()",
             h->clock ? "acceptanceSuite(ListChecks.self)?.recordCloseWake(wake.timer != nil)"
                      : "acceptanceSuite(ListChecks.self)?.recordCloseWake(false)", "");
    if (h->images)
        optional(h, h->image_acceptance, "configureImageMountProbe(_ view: SceneImageView)",
                 "\n    let probe = acceptanceSuite(ImageProductChecks.self)?.mountProbe\n"
                 "    view.mountProbe = probe\n"
                 "    probe?.configured(view)\n  ", "");
    if (h->canvas_acceptance)
        put_text(&h->out, "  var canvasPixels: ResidentCanvasPixels {\n"
                          "    if let existing = acceptanceSuite(ResidentCanvasPixels.self) { return existing }\n"
                          "    let created = ResidentCanvasPixels(self)\n"
                          "    acceptanceSuites.append(created)\n"
                          "    return created\n"
                          "  }\n");
    if (any)
        optional(h, h->canvas_acceptance, "prepareAcceptanceTraitsOnMount()", "canvasPixels.prepareTraitsOnMount()", "");
    bool images = h->canvas_acceptance && h->images;
    optional(h, h->canvas_acceptance, "seedCanvasRevision(_ revision: inout Revision)",
             "\n    if canvasPixels.refuseNextDrawing(revision) { revision = Revision(exact_revision_wrong_base(revision.raw)!) }\n  ", "");
    optional(h, h->canvas_acceptance, "notifyCanvasPublished()", "canvasPixels.published()", "");
    optional(h, h->canvas_acceptance, "notifyCanvasRefused(_ error: Error)", "canvasPixels.refused(error)", "");
    optional(h, images && h->resident, "exerciseDeferredCanvasOpen()", "canvasPixels.exerciseDeferredOpen()", "");
    optional(h, images, "notifyCanvasImageMountAcknowledged()", "canvasPixels.acknowledgedImageMount()", "");
}
