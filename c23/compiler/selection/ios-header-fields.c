// apple/tool/src/build/captured_inputs.rs and sharing.rs
#include "ios-header.h"

static const char secure_capture[] =
    "struct FieldCapture {\n"
    "  var isSecure = false\n"
    "  @inline(__always) static func editing(_ field: UITextField, allowed: Bool, marked: Bool) -> Self {\n"
    "    allowed || marked ? Self().extending(field) : Self()\n"
    "  }\n"
    "  @inline(__always) func extending(_ field: UITextField) -> Self {\n"
    "    Self(isSecure: isSecure || field.isSecureTextEntry)\n"
    "  }\n"
    "}\n"
    "@inline(__always) func fieldComposition(_ text: String, _ capture: FieldCapture) -> FieldComposition {\n"
    "  FieldComposition(candidate: text, capture: capture)\n"
    "}\n"
    "extension SessionView {\n"
    "  func compositionCapture(_ id: UInt32, extending capture: FieldCapture) -> FieldCapture {\n"
    "    if let held = composingFields[id]?.capture, held.isSecure { return held }\n"
    "    return capture\n"
    "  }\n"
    "  func retainCompositionCapture(_ id: UInt32, _ capture: FieldCapture) {\n"
    "    if capture.isSecure && composingFields[id]?.capture.isSecure == false {\n"
    "      composingFields[id]?.capture = capture\n"
    "    }\n"
    "  }\n"
    "  func clearCompositionCapture(_ id: UInt32) {\n"
    "    if composingFields[id]?.capture.isSecure == true { composingFields[id]?.capture = FieldCapture() }\n"
    "  }\n"
    "  @inline(__always) func consumeQueuedFieldCapture(_ id: UInt32, _ capture: FieldCapture) {\n"
    "    if capture.isSecure, let field = views[id] as? UITextField,\n"
    "      field.markedTextRange == nil\n"
    "    {\n"
    "      clearCompositionCapture(id)\n"
    "    }\n"
    "  }\n"
    "}\n";

static const char simple_capture[] =
    "struct FieldCapture {\n"
    "  @inline(__always) var isSecure: Bool { false }\n"
    "  @inline(__always) init(isSecure _: Bool = false) {}\n"
    "  @inline(__always) static func editing(_ field: UITextField, allowed: Bool, marked: Bool) -> Self {\n"
    "    Self()\n"
    "  }\n"
    "  @inline(__always) func extending(_ field: UITextField) -> Self { self }\n"
    "}\n"
    "@inline(__always) func fieldComposition(_ text: String, _ capture: FieldCapture) -> FieldComposition {\n"
    "  FieldComposition(candidate: text)\n"
    "}\n"
    "extension SessionView {\n"
    "  @inline(__always) func compositionCapture(_ id: UInt32, extending capture: FieldCapture) -> FieldCapture {\n"
    "    capture\n"
    "  }\n"
    "  @inline(__always) func retainCompositionCapture(_ id: UInt32, _ capture: FieldCapture) {}\n"
    "  @inline(__always) func clearCompositionCapture(_ id: UInt32) {}\n"
    "  @inline(__always) func consumeQueuedFieldCapture(_ id: UInt32, _ capture: FieldCapture) {}\n"
    "}\n";

static const char post_text[] =
    "@inline(__always) func postFieldText(\n"
    "  _ session: UnsafeMutableRawPointer, _ target: UnsafePointer<ExactSceneTarget>,\n"
    "  _ identity: OpaquePointer, _ bytes: UnsafePointer<UInt8>?, _ count: Int,\n"
    "  _ capture: FieldCapture, _ queued: UnsafeMutablePointer<Bool>\n"
    ") -> Bool {\n";

static const char held_capture[] =
    "private enum UnpostedFieldCapture {\n"
    "  static let key = unsafeBitCast(UnpostedFieldCapture.self, to: UnsafeRawPointer.self)\n"
    "}\n"
    "extension SessionView {\n"
    "  func holdUnpostedFieldCapture(_ id: UInt32, _ field: UITextField, _ composition: FieldComposition) {\n"
    "    let readers = SceneFlag.fieldInput | SceneFlag.fieldSubmit\n"
    "    guard composition.capture.isSecure, let settled = composition.settlementText,\n"
    "      let node = snapshot?.node(id), node.flags & readers == readers\n"
    "    else { return }\n"
    "    worked(\"unposted-capture-check\", id)\n"
    "    let value = field.text ?? \"\"\n"
    "    guard !settled.utf8.elementsEqual(value.utf8) else { return }\n"
    "    objc_setAssociatedObject(field, UnpostedFieldCapture.key, value, .OBJC_ASSOCIATION_COPY_NONATOMIC)\n"
    "  }\n"
    "  func unpostedFieldCapture(_ field: UITextField, matching value: String) -> FieldCapture? {\n"
    "    worked(\"unposted-capture-lookup\", UInt32(clamping: field.tag))\n"
    "    let held = objc_getAssociatedObject(field, UnpostedFieldCapture.key) as? String\n"
    "    return held?.utf8.elementsEqual(value.utf8) == true ? FieldCapture(isSecure: true) : nil\n"
    "  }\n"
    "  func clearUnpostedFieldCapture(_ field: UITextField) {\n"
    "    objc_setAssociatedObject(field, UnpostedFieldCapture.key, nil, .OBJC_ASSOCIATION_COPY_NONATOMIC)\n"
    "  }\n"
    "}\n";

static const char no_capture[] =
    "extension SessionView {\n"
    "  @inline(__always) func holdUnpostedFieldCapture(_ id: UInt32, _ field: UITextField, _ composition: FieldComposition) {}\n"
    "  @inline(__always) func unpostedFieldCapture(_ field: UITextField, matching value: String) -> FieldCapture? { nil }\n"
    "  @inline(__always) func clearUnpostedFieldCapture(_ field: UITextField) {}\n"
    "}\n";

static const char read_completion[] =
    "\n"
    "func readFieldCompletion(_ session: UnsafeMutableRawPointer, _ interaction: UInt32,\n"
    "    _ cursor: inout Int, _ reported: Bool?) -> Bool? {\n"
    "  var accepted = false\n"
    "  return exact_clock_shown_field_verdict(session, interaction, &cursor, &accepted) ? accepted : nil\n"
    "}\n";

static const char post_completion[] =
    "\n"
    "func postFieldCompletion(_ session: UnsafeMutableRawPointer, _ target: UnsafePointer<ExactSceneTarget>,\n"
    "    _ owner: OpaquePointer, _ generation: UInt32, _ interaction: UInt32, _ offset: UInt32,\n"
    "    _ bytes: UnsafePointer<UInt8>?, _ count: Int, _ secure: Bool,\n"
    "    _ queued: UnsafeMutablePointer<Bool>, _ cursor: UnsafeMutablePointer<Int>) -> Bool {\n"
    "  exact_clock_shown_field_completed(session, target, owner, generation, interaction, offset,\n"
    "      bytes, count, secure, queued)\n"
    "}\n"
    "func readFieldCompletion(_ session: UnsafeMutableRawPointer, _ interaction: UInt32,\n"
    "    _ cursor: inout Int, _ reported: Bool?) -> Bool? { reported }\n";

static void field_entries(struct ios_links *h, struct builder *header) {
    struct builder *swift = &h->out;
    put(header, TEXT("bool exact_clock_shown_field_edit_queued(void *, uint32_t, uint32_t);\n"));
    put(swift, TEXT("let exact_session_field_edit_queued = exact_clock_shown_field_edit_queued\n"));
    bool secure = h->secure_field && h->captured_shown;
    put(swift, TEXT("struct FieldComposition {\n  var candidate: String?\n  var atAssignment: String?\n"));
    if (secure)
        put(swift, TEXT("  var capture = FieldCapture()\n"));
    put(swift, TEXT("  var settlementText: String? { atAssignment ?? candidate }\n}\n"));
    put(swift, slice_of(secure ? secure_capture : simple_capture));
    put(swift, slice_of(secure && h->field_submit ? held_capture : no_capture));
    if (h->captured_shown) {
        put(swift, slice_of(post_text));
        if (secure) {
            put(header, TEXT("bool exact_clock_shown_text_with_capture(void *, const ExactSceneTarget *, const ExactShownIdentity *, const uint8_t *, size_t, bool, bool *);\n"));
            put(swift, TEXT("  return exact_clock_shown_text_with_capture(session, target, identity, bytes, count, capture.isSecure, queued)\n"));
        } else {
            put(swift, TEXT("  return exact_session_text(session, target, identity, bytes, count, queued)\n"));
        }
        put(swift, TEXT("}\n"));
    }
    if (h->field_completion) {
        if (h->captured_clock) {
            put(header, TEXT("bool exact_clock_shown_field_completed_with_cursor(void *, const ExactSceneTarget *, const ExactShownIdentity *, uint32_t, uint32_t, uint32_t, const uint8_t *, size_t, bool, bool *, size_t *);\n"
                             "bool exact_clock_shown_field_verdict(void *, uint32_t, size_t *, bool *);\n"));
            put(swift, TEXT("let postFieldCompletion = exact_clock_shown_field_completed_with_cursor\n"));
            put(swift, slice_of(read_completion));
        } else {
            put(header, TEXT("bool exact_clock_shown_field_completed(void *, const ExactSceneTarget *, const ExactShownIdentity *, uint32_t, uint32_t, uint32_t, const uint8_t *, size_t, bool, bool *);\n"));
            put(swift, slice_of(post_completion));
        }
    }
    put(swift, TEXT("extension SessionView { @inline(__always) func discardFieldDraft<T>(_ id: T, retainingCapture: Bool) {} }\n"));
    if (!h->field_submit) {
        put(swift, TEXT("extension SessionView { func rememberFieldDelivery(_ id: UInt32, _ value: String) {}; func settleFieldDelivery(_ id: UInt32, _ field: UITextField) {}; func clearRecycledFieldSubmit(_ field: UITextField) {} }\n"));
        return;
    }
    if (h->next_on_pad) {
        static const char next[] = {
#embed "../../../apple/swift/FieldNext.swift"
        };
        put(swift, (struct slice){next, sizeof next});
    } else {
        put(swift, TEXT("let nextFieldTitle: String? = nil\n"));
    }
    put(header, TEXT("bool exact_clock_shown_submit(void *, const ExactSceneTarget *, const ExactShownIdentity *, bool *);\n"));
    put(swift, TEXT("let postFieldSubmit = exact_clock_shown_submit\n"));
}

void ios_header_fields(struct ios_links *h, struct builder *header) {
    if (h->field_commands) {
        put(header, TEXT("uint32_t exact_clock_shown_take_host_commands(void *, void *, void (*)(void *, uint32_t, uint32_t));\n"
                         "uint32_t exact_clock_shown_acknowledge_host_commands(void *, const ExactSceneAcknowledgement *, void *, void (*)(void *, uint32_t, uint32_t));\n"));
        put(&h->out, TEXT("let takeFieldCommands = exact_clock_shown_take_host_commands\n"
                          "let acknowledgeFieldCommands = exact_clock_shown_acknowledge_host_commands\n"));
    }
    if (h->field)
        field_entries(h, header);
    const struct {
        bool selected;
        const char *name;
    } installers[] = {
        {h->field_policy, "field_policy"},
        {h->field_submit, "field_submit"},
        {h->keys, "key_receiver"},
        {h->hover, "hover_receiver"},
        {h->gesture_commits, "gesture_receiver"},
    };
    struct slice_list calls = {};
    for (size_t i = 0; i < sizeof installers / sizeof *installers; ++i) {
        if (!installers[i].selected)
            continue;
        struct slice symbol = format("exact_clock_shown_install_{}", installers[i].name);
        put_format(header, "bool {}(void *);\n", symbol);
        PUSH(&calls, format("{}(session)", symbol));
    }
    if (!calls.count)
        put(&h->out, TEXT("@inline(__always) func installAppInputs(_ session: UnsafeMutableRawPointer) -> Bool { true }\n"));
    else
        put_format(&h->out, "func installAppInputs(_ session: UnsafeMutableRawPointer) -> Bool {{ {} }}\n",
                   slice_join(calls, TEXT(" && ")));
}
