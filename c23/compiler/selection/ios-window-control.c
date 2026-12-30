// apple/tool/src/build/control_hooks.rs
#include "ios-links.h"

static void accents(struct ios_links *h) {
    if (h->window_tint)
        put_text(&h->out,
                 "@MainActor private let appAccent: UIColor? = {\n"
                 "  guard let value = Bundle.main.object(forInfoDictionaryKey: \"ExactAccentColor\") "
                 "else { return nil }\n"
                 "  guard let pair = value as? [UInt32], pair.count == 2 else {\n"
                 "    preconditionFailure(\"Rebuild the app with a light and dark ExactAccentColor pair\")\n"
                 "  }\n"
                 "  return controlColour(pair[0], pair[1])\n"
                 "}()\n"
                 "@MainActor func applyWindowAccent(_ window: UIWindow) {\n"
                 "  if let appAccent { window.tintColor = appAccent }\n"
                 "}\n");
    if (!h->radio_segments)
        return;
    const char *signature = "applySegmentAccent(_ control: UISegmentedControl)";
    if (!h->window_tint)
        ios_fallback(h, signature, "");
    else
        ios_method(h, "@MainActor ", signature,
                   "\n    guard appAccent != nil else { return }\n"
                   "    control.selectedSegmentTintColor = .tintColor\n"
                   "    let ink = UIColor { UIColor.tintColor.contrastingForeground(with: $0) }\n"
                   "    control.setTitleTextAttributes([.foregroundColor: ink], for: .selected)\n  ");
}

static void control_flag(struct builder *out, const char *name, bool selected) {
    put_format(out, "@inline(__always) func links{}() -> Bool {{ {} }}\n", name, selected);
}

static void linked_controls(struct ios_links *h) {
    struct builder *out = &h->out;
    if (h->file_picker)
        control_flag(out, "FileCancel", h->file_cancel);
    if (h->slider || h->stepper)
        control_flag(out, "SliderText", h->slider_text);
    if (h->slider)
        control_flag(out, "SliderNeutral", h->slider_neutral);
    if (h->select_control) {
        control_flag(out, "LiveOptions", h->live_options);
        control_flag(out, "OptionGroups", h->option_groups);
        control_flag(out, "OptionLines", h->option_lines);
    }
    if (h->radio_segments && h->scroll_touch)
        put_text(out, "extension RadioSegments: SceneTapTarget {}\n");
    if (!h->radio_segments)
        put_text(out, "struct RadioGroups {\n  @inline(__always) func dispose() {}\n}\n");
}

static void picked_files(struct ios_links *h) {
    if (!h->file_picker && !h->paste)
        return;
    if (h->picked_files)
        put_text(&h->out, "@_spi(Picker) import ExactAppModules\n");
    const char *attr = "@MainActor @inline(__always) ";
    const char *register_files = "\n    let host = AppModuleHost.owned(by: view)\n"
                                 "    let services = host.services as? ExactSDKHost ?? ExactSDKHost(anchor: view)\n"
                                 "    host.services = services\n"
                                 "    services.registerPickedFiles(directory, paths: paths)\n";
    ios_method(h, attr, "registerPickedFiles(_ view: SessionView, _ directory: URL, _ paths: [String])",
               h->picked_files ? register_files : "");
    if (h->paste) {
        const char *forget = "\n    (AppModuleHost.attached(to: view)?.services as? ExactSDKHost)?"
                             ".forgetPickedFiles(directory)\n";
        ios_method(h, attr, "forgetPickedFiles(_ view: SessionView, _ directory: URL)",
                   h->picked_files ? forget : "");
    }
}

static void select_value(struct ios_links *h, bool scopes) {
    struct builder *out = &h->out;
    put_text(out, "@MainActor @inline(__always) func resetRecycledSelectHook(_ view: SessionView, "
                  "_ child: UIView) { (child as? SceneSelect)?.removeOptions()\n");
    if (scopes)
        put_text(out, "(child as? SearchSegments)?.removeOptions()");
    put_text(out, " }\n                 extension SessionView { @discardableResult func deliverSelectValue("
                  "_ id: UInt32, _ value: String, completion: ((Bool) -> Void)? = nil) -> Bool { "
                  "guard let session, let snapshot, let n = snapshot.node(id), "
                  "snapshot.acceptsTarget(id, generation: n.generation), "
                  "n.flags & SceneFlag.disabled == 0 else { return false }; "
                  "let target = ExactSceneTarget(revision: snapshot.header.revision, node: n.node, "
                  "generation: n.generation); ");
    if (h->captured_shown || h->canvas_field_events)
        put_text(out, "guard let shown = snapshot.shown(target) else { return false }; "
                      "var t = shown.target; var queued = false; "
                      "let ok = Array(value.utf8).withUnsafeBufferPointer { exact_session_text(session, &t, "
                      "shown.authority.raw, $0.baseAddress, $0.count, &queued) }; "
                      "if !ok { refuse(sessionError()) }; "
                      "if queued { runPosted(shown: true, activation: true, completion: completion) }\n"
                      "    return queued");
    else
        put_text(out, "var t = target; let ok = Array(value.utf8).withUnsafeBufferPointer { "
                      "exact_session_text(session, &t, $0.baseAddress, $0.count) }; "
                      "if !ok { refuse(sessionError()) }; runPosted(activation: true, completion: completion)\n"
                      "    return true");
    put_text(out, "\n  } }\n");
}

static void length_override(struct builder *out, const char *editor) {
    put_text(out, editor);
    put_text(out, " {\n"
                  "  override func unmarkText() {\n"
                  "    limitMark { super.setMarkedText($0, selectedRange: $1) }\n"
                  "    super.unmarkText()\n"
                  "  }\n"
                  "}\n");
}

static void editors(struct ios_links *h, struct builder *types) {
    struct builder *out = &h->out;
    put_text(types, "  case SceneKind.field.rawValue:\n");
    const char *base = h->growing_textarea ? "GrowingTextArea" : "SceneTextArea";
    if (h->field_decorations) {
        put_format(out, "typealias DecoratedTextAreaBase = {}\n", base);
        base = "DecoratedTextArea";
    }
    if (h->field_atoms) {
        put_format(out, "typealias AtomTextAreaBase = {}\n", base);
        base = h->field_presses ? "PressTextArea" : "AtomTextArea";
    }
    if (h->paste) {
        if (h->textarea) {
            put_format(out, "typealias PasteAreaBase = {}\n", base);
            base = "PasteArea";
        }
        const char *field = h->padded_fields ? "InsetTextField" : h->field_length ? "LimitedTextField" : "UITextField";
        put_format(out, "typealias PasteFieldBase = {}\n", field);
    }
    if (h->textarea && h->markdown)
        put_format(out, "typealias MarkdownTextAreaBase = {}\n", base);
    put_text(out, "@MainActor func installEditor(_ view: SessionView, _ child: UIView) {\n"
                  "  if let field = child as? UITextField { view.installField(field) }\n");
    if (h->textarea) {
        put_format(types, "    if node.flags & SceneFlag.fieldMultiline != 0 {{ return {}.self }}\n",
                   h->markdown ? "MarkdownTextArea" : base);
        put_text(out, "  if let area = child as? SceneTextArea { view.installTextArea(area) }\n");
    }
    put_text(out, "}\n");
    if (h->search_field && !h->padded_fields)
        put_format(out, "extension SessionView {{ typealias PlatformSearchField = {} }}\n",
                   h->field_length ? "LimitedSearchField" : "UISearchTextField");
    if (h->field_length) {
        if (h->textarea)
            length_override(out, "extension SceneTextArea");
        length_override(out, h->padded_fields ? "extension InsetTextField" : "class LimitedTextField: UITextField");
        if (h->search_field)
            length_override(out, h->padded_fields ? "extension InsetSearchTextField"
                                                  : "final class LimitedSearchField: UISearchTextField");
    }
    if (h->search_field && h->alerts)
        put_text(types, "    if view.adoptedPromptFields.contains(node.node), let prompt = view.views[node.node] "
                        "{ return type(of: prompt) }\n");
    if (h->search_field)
        put_text(types, "    return singleLineFieldType(view, node)\n");
    else
        put_text(types, "    return (view.views[node.node] as? UITextField).map { Swift.type(of: $0) } "
                        "?? SessionView.PlatformTextField.self\n");
}

static void control_views(struct ios_links *h, bool scopes) {
    enum face { VIEW_FACE, CONTROL_FACE, PICKER_FACE };
    const struct {
        bool linked;
        const char *kind, *name, *args;
        enum face face;
    } controls[] = {
        {h->images, "image", "ImageView", nullptr, VIEW_FACE},
        {h->vectors, "svg", "VectorView", nullptr, VIEW_FACE},
        {h->button, "button", "Button", "type: .system", VIEW_FACE},
        {h->slider, "range", "Slider", nullptr, CONTROL_FACE},
        {h->stepper, "stepper", "Stepper", nullptr, CONTROL_FACE},
        {h->select_control, "select", "Select", "type: .system", CONTROL_FACE},
        {h->switch_control, "switch", "Switch", "", CONTROL_FACE},
        {h->file_picker, "file", "FilePicker", nullptr, PICKER_FACE},
        {h->color_well, "color", "ColorWell", nullptr, PICKER_FACE},
        {h->date_picker.day, "date", "DatePicker", nullptr, PICKER_FACE},
        {h->date_picker.time, "time", "TimePicker", nullptr, PICKER_FACE},
        {h->date_picker.date_time, "datetimelocal", "DateTimePicker", nullptr, PICKER_FACE},
    };
    struct builder types = {}, factories = {}, faces = {}, pickers = {};
    if (scopes) {
        put_text(&types, "  case SceneKind.select.rawValue where (view.snapshot?.row(node.node, .formcontrol) "
                         "as ExactSceneFormControl?)?.flags == 256: return SearchSegments.self\n");
        put_text(&factories, "  if type == SearchSegments.self { return SearchSegments() }\n");
        put_text(&faces, "  case SceneKind.select.rawValue where view.views[id] is SearchSegments: "
                         "(view.views[id] as? SearchSegments)?.apply(view, id)\n");
    }
    for (size_t i = 0; i < sizeof controls / sizeof *controls; ++i) {
        if (!controls[i].linked)
            continue;
        const char *kind = controls[i].kind, *name = controls[i].name;
        put_format(&types, "  case SceneKind.{}.rawValue: return Scene{}.self\n", kind, name);
        if (controls[i].args)
            put_format(&factories, "  if type == Scene{}.self {{\n"
                                   "    let control = Scene{}({})\n"
                                   "    control.host = view\n"
                                   "    return control\n"
                                   "  }}\n", name, name, controls[i].args);
        if (controls[i].face == PICKER_FACE) {
            if (pickers.length)
                put_text(&pickers, " || ");
            put_format(&pickers, "child is Scene{}", name);
            put_format(&faces, "  case SceneKind.{}.rawValue: (view.views[id] as? Scene{})?.apply(view, id)\n",
                       kind, name);
        } else if (controls[i].face == CONTROL_FACE)
            put_format(&faces, "  case SceneKind.{}.rawValue: view.sync{}Face(id)\n", kind, name);
    }
    if (h->reader) {
        put_text(&types, "  case SceneKind.webview.rawValue: return ExactWebViewReader.self\n");
        put_text(&faces, "  case SceneKind.webview.rawValue: syncReaderFace(view, id)\n");
    }
    if (h->control_label)
        put_text(&types, "  case SceneKind.box.rawValue: return (view.snapshot?.row(node.node, .formcontrol) "
                         "as ExactSceneFormControl?) == nil ? nil : SceneControlLabel.self\n");
    if (h->text_controls) {
        put_text(&types, "  case SceneKind.text.rawValue: return node.flags & SceneFlag.pressable != 0 "
                         "? TextControl.self : nil\n");
        put_text(&faces, "  case SceneKind.text.rawValue: (view.views[id] as? TextControl)?.apply(view, id)\n");
    }
    if (h->field)
        editors(h, &types);
    struct builder *out = &h->out;
    if (types.length)
        put_format(out, "@MainActor func selectedViewType(_ view: SessionView, _ node: ExactSceneNode) "
                        "-> UIView.Type? {{\n  switch node.kind {{\n{}  default: return nil\n  }}\n}}\n", types);
    if (factories.length)
        put_format(out, "@MainActor func makeControlView(_ view: SessionView, _ type: UIView.Type) "
                        "-> UIView? {{\n{}  return nil\n}}\n", factories);
    if (faces.length)
        put_format(out, "@MainActor func applyControlFace(_ view: SessionView, _ id: UInt32, _ kind: UInt32) "
                        "{{\n  switch kind {{\n{}  default: break\n  }}\n}}\n", faces);
    if (pickers.length)
        put_format(out, "@MainActor @inline(__always) func isSystemPicker(_ view: SessionView, "
                        "_ child: UIView) -> Bool {{ {} }}\n", pickers);
}

bool ios_control_hooks(struct ios_links *h) {
    if (h->header_search && h->field_selection)
        put_text(&h->out, "extension SearchClear {\n"
                          "  @MainActor @objc func textFieldDidChangeSelection(_ field: UITextField) {\n"
                          "    original?.textFieldDidChangeSelection?(field)\n"
                          "    selectionObserver(field)?.observe(field)\n"
                          "  }\n"
                          "}\n");
    accents(h);
    linked_controls(h);
    picked_files(h);
    bool scopes = h->select_control && (h->owner.search_controls || h->owner.reloadable);
    if (h->select_control)
        select_value(h, scopes);
    control_views(h, scopes);
    return true;
}
