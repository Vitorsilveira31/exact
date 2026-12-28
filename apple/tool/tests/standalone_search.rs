#![cfg(target_os = "macos")]

//! Compare standalone search editors with UIKit, including custom insets in both directions.
//! Mutations omit the search hint, field padding or local draft.

use exact_apple_tool::{root, simulator::Simulator};
use std::fs;
use std::path::Path;
use std::process::Command;

fn sim_sdk() -> String {
    let out = Command::new("xcrun")
        .args(["--sdk", "iphonesimulator", "--show-sdk-path"])
        .output()
        .expect("xcrun --sdk iphonesimulator --show-sdk-path");
    assert!(out.status.success());
    String::from_utf8(out.stdout).unwrap().trim().to_owned()
}

fn sim_target() -> String {
    let arch = std::env::consts::ARCH;
    let swift_arch = if arch == "aarch64" { "arm64" } else { "x86_64" };
    format!("{swift_arch}-apple-ios16.0-simulator")
}

fn compile_swift(header: &Path, files: &[&Path], defines: &[&str], out_bin: &Path) {
    let sdk = sim_sdk();
    let triple = sim_target();
    let mut args = vec![
        "swiftc".to_owned(),
        "-parse-as-library".to_owned(),
        "-sdk".to_owned(),
        sdk,
        "-target".to_owned(),
        triple,
        "-swift-version".to_owned(),
        "5".to_owned(),
        "-import-objc-header".to_owned(),
        header.to_str().unwrap().to_owned(),
    ];
    for def in defines {
        args.push("-D".to_owned());
        args.push((*def).to_owned());
    }
    for file in files {
        args.push(file.to_str().unwrap().to_owned());
    }
    args.push("-o".to_owned());
    args.push(out_bin.to_str().unwrap().to_owned());
    let out = Command::new("xcrun")
        .args(&args)
        .output()
        .expect("run swiftc");
    assert!(
        out.status.success(),
        "swiftc failed:\n{}",
        String::from_utf8_lossy(&out.stderr)
    );
}

const HARNESS_SWIFT: &str = r#"
import Foundation
import ObjectiveC
import UIKit

enum KeyboardHost {
  @MainActor static func firstResponder(in window: UIWindow) -> UIResponder? { nil }
}
extension SessionView {
  func focusEditor(_ id: UInt32) -> Bool { views[id]?.isFirstResponder == true }
}
extension NSTextLayoutManager {
  func frame(of range: NSRange, _ font: (Int) -> PlatformFont?) -> CGRect? { nil }
}

final class ShownAuthority {
  let raw = OpaquePointer(bitPattern: 0x100)!
}
struct ShownTarget {
  var target: ExactSceneTarget
  let authority = ShownAuthority()
}
struct FieldCapture {
  var isSecure: Bool { false }
  static func editing(_ field: UITextField, allowed: Bool, marked: Bool) -> Self { Self() }
  func extending(_ field: UITextField) -> Self { self }
}
struct FieldComposition {
  var candidate: String?
  var atAssignment: String?
  var settlementText: String? { atAssignment ?? candidate }
}
func fieldComposition(_ text: String, _ capture: FieldCapture) -> FieldComposition {
  FieldComposition(candidate: text)
}
func exact_session_field_edit_queued(
  _ session: UnsafeMutableRawPointer, _ id: UInt32, _ generation: UInt32
) -> Bool { false }

func stringBytes(_ read: (UnsafeMutablePointer<Int>) -> UnsafePointer<UInt8>?) -> String {
  var count = 0
  guard let ptr = read(&count), count > 0 else { return "" }
  return String(decoding: UnsafeBufferPointer(start: ptr, count: count), as: UTF8.self)
}

func exact_snapshot_side_text(
  _ raw: UnsafeRawPointer?, _ table: UInt32, _ key: UInt64,
  _ count: UnsafeMutablePointer<Int>
) -> UnsafePointer<UInt8>? {
  guard let raw, table == SceneTable.fieldhints.rawValue else {
    count.pointee = 0
    return nil
  }
  let snap = Unmanaged<Snapshot>.fromOpaque(raw).takeUnretainedValue()
  guard let entry = snap.placeholderBuffers[UInt32(key)] else {
    count.pointee = 0
    return nil
  }
  count.pointee = entry.1
  return UnsafePointer(entry.0)
}

private final class NativeSearchMarker {
  static let key = unsafeBitCast(NativeSearchMarker.self, to: UnsafeRawPointer.self)
}

@MainActor func markNativeSearchField(_ field: UISearchTextField) {
  objc_setAssociatedObject(
    field, NativeSearchMarker.key, NativeSearchMarker(), .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
}

@MainActor func nativeSearchField(_ view: UIView?) -> Bool {
  guard let field = view as? UISearchTextField else { return false }
  return objc_getAssociatedObject(field, NativeSearchMarker.key) != nil
}

@MainActor func searchFieldOwner(_ field: UITextField) -> SessionView? { nil }
@MainActor func searchKeyboardDefaults(
    _ field: UITextField, _ keyboard: inout UIKeyboardType, _ correction: inout UITextAutocorrectionType
) {}

@MainActor func postFieldText(
  _ session: UnsafeMutableRawPointer, _ target: UnsafePointer<ExactSceneTarget>,
  _ identity: OpaquePointer, _ bytes: UnsafePointer<UInt8>?, _ count: Int,
  _ capture: FieldCapture, _ queued: UnsafeMutablePointer<Bool>
) -> Bool {
  let text =
    bytes.map { String(decoding: UnsafeBufferPointer(start: $0, count: count), as: UTF8.self) }
    ?? ""
  let host = Unmanaged<SessionView>.fromOpaque(session).takeUnretainedValue()
  host.postedTexts.append((target.pointee.node, text))
  queued.pointee = true
  return true
}

final class Snapshot {
  var raw: UnsafeMutableRawPointer { Unmanaged.passUnretained(self).toOpaque() }
  var header = ExactSceneHeader()
  var nodes: [UInt32: ExactSceneNode] = [:]
  var texts: [UInt32: String] = [:]
  var fonts: [UInt32: Float] = [:]
  var colours: [UInt32: ExactSceneTextColour] = [:]
  var insets: [UInt32: ExactSceneFieldInsets] = [:]
  var hints: [UInt32: ExactSceneFieldHints] = [:]
  var placeholderBuffers: [UInt32: (UnsafeMutablePointer<UInt8>, Int)] = [:]
  var inertIds = Set<UInt32>()

  init() {
    header.revision = 1
    header.generation = 1
  }

  deinit {
    for (_, (ptr, _)) in placeholderBuffers { ptr.deallocate() }
  }

  func setPlaceholder(_ id: UInt32, _ value: String) {
    if let old = placeholderBuffers.removeValue(forKey: id) { old.0.deallocate() }
    let bytes = Array(value.utf8)
    let buf = UnsafeMutablePointer<UInt8>.allocate(capacity: max(1, bytes.count))
    bytes.withUnsafeBufferPointer {
      if let base = $0.baseAddress { buf.initialize(from: base, count: bytes.count) }
    }
    placeholderBuffers[id] = (buf, bytes.count)
  }

  func node(_ id: UInt32) -> ExactSceneNode? { nodes[id] }
  func text(_ id: UInt32) -> String { texts[id] ?? "" }
  func font(_ id: UInt32) -> Float? { fonts[id] }
  func inert(_ id: UInt32) -> Bool { inertIds.contains(id) }
  func acceptsTarget(_ id: UInt32, generation: UInt32) -> Bool {
    !inert(id) && node(id)?.generation == generation
  }
  func shown(_ target: ExactSceneTarget) -> ShownTarget? { ShownTarget(target: target) }
  func nativeTarget(_ id: UInt32) -> ExactSceneTarget? {
    node(id).map { ExactSceneTarget(revision: 1, node: id, generation: $0.generation) }
  }
  func row<T>(_ id: UInt32, _ table: SceneTable) -> T? {
    switch table {
    case .fieldhints: return hints[id] as? T
    case .textcolour: return colours[id] as? T
    case .fieldinsets: return insets[id] as? T
    default: return nil
    }
  }
}

extension SessionView {
  @discardableResult func nativeInput(
    _ target: ExactSceneTarget, _ kind: SceneNativeEvent, request: UInt64, value: String
  ) -> Bool {
    if kind == .compositionend { completions.append(value) }
    return true
  }
}

final class SessionView: UIView {
  let textAreaSelections = TextAreaSelections()
  var session: UnsafeMutableRawPointer? { Unmanaged.passUnretained(self).toOpaque() }
  var postedTexts: [(UInt32, String)] = []
  var completions: [String] = []
  var snapshot: Snapshot? = Snapshot()
  var views: [UInt32: UIView] = [:]
  var adoptedPromptFields = Set<UInt32>()
  var fieldValues: [UInt32: String] = [:]
  enum FieldUpdate { case input, assignment, composition }
  var dirtyFields: [UInt32: (text: String?, source: FieldUpdate)] = [:]
  var changeDrafts: [UInt32: FieldChangeDraft] = [:]
  var composingFields: [UInt32: FieldComposition] = [:]
  var postedRuns = 0
  var acknowledgement: CFRunLoopObserver?

  func worked(_ kind: String, _ id: UInt32) {}
  func listensToFieldEdits() -> Bool { true }
  func refuse(_ msg: String) {}
  func rememberFloatingSearch(_ field: UITextField) {}
  func sessionError() -> String { "err" }
  func runPosted(shown: Bool = false) {}
  func platformFont(_ id: UInt32) -> UIFont {
    UIFont.systemFont(ofSize: CGFloat(snapshot?.font(id) ?? 17))
  }
  func packedControlColour(_ light: UInt32, _ dark: UInt32) -> UIColor {
    UIColor(
      red: CGFloat(light >> 24 & 255) / 255, green: CGFloat(light >> 16 & 255) / 255,
      blue: CGFloat(light >> 8 & 255) / 255, alpha: CGFloat(light & 255) / 255)
  }
  func deliverFieldInput(
    _ session: UnsafeMutableRawPointer, _ target: ExactSceneTarget, _ delivered: String,
    _ capture: FieldCapture
  ) {
    guard let shown = snapshot?.shown(target) else { settleFields(); return }
    _ = deliverText(shown, delivered, capture: capture)
  }
  func compositionCapture(_ id: UInt32, extending capture: FieldCapture) -> FieldCapture { capture }
  func retainCompositionCapture(_ id: UInt32, _ capture: FieldCapture) {}
  func clearCompositionCapture(_ id: UInt32) {}
  func consumeQueuedFieldCapture(_ id: UInt32, _ capture: FieldCapture) {}
  func rememberFieldDelivery(_ id: UInt32, _ value: String) {}
  func settleFieldDelivery(_ id: UInt32, _ field: TextInputView) {}
  func holdUnpostedFieldCapture(_ id: UInt32, _ field: UITextField, _ composition: FieldComposition) {}
  func clearUnpostedFieldCapture(_ field: UITextField) {}
  func applyFieldSpacing(_ field: UITextField, _ id: UInt32) {}
}

#if UNPADDED
extension SessionView {
  typealias PlatformTextField = LimitedTextField
  @inline(__always) func applyFieldInsets(_ field: UITextField, _ id: UInt32) {}
  @inline(__always) func fieldContentInsets(_ id: UInt32) -> UIEdgeInsets { .zero }
}
#else
extension SessionView { typealias PlatformTextField = InsetTextField }
#endif

final class Keyboard: UITextInputMode {
  var language = "en-US"
  var sendsEdits = false
  var splitsKey = false
  override var primaryLanguage: String? { language }
}

@MainActor
@main
struct Runner {
  static func fail(_ msg: String) -> Never {
    fputs("FAIL: \(msg)\n", stderr)
    exit(1)
  }
  static func check(_ cond: Bool, _ msg: String) {
    if !cond { fail(msg) }
  }
  static func wait(_ done: () -> Bool) {
    let deadline = Date(timeIntervalSinceNow: 10)
    while !done() && deadline.timeIntervalSinceNow > 0 {
      RunLoop.main.run(mode: .default, before: Date(timeIntervalSinceNow: 0.02))
    }
  }
  static func near(_ a: CGRect, _ b: CGRect) -> Bool {
    abs(a.minX - b.minX) < 0.01 && abs(a.minY - b.minY) < 0.01
      && abs(a.width - b.width) < 0.01 && abs(a.height - b.height) < 0.01
  }
  static func makeNode(_ id: UInt32, flags: UInt32) -> ExactSceneNode {
    var n = ExactSceneNode()
    n.node = id
    n.generation = 1
    n.kind = SceneKind.field.rawValue
    n.flags = flags
    return n
  }
  static func makeHints(
    _ id: UInt32, keyboard: UInt32, returnkey: UInt32, search: UInt32
  ) -> ExactSceneFieldHints {
    var h = ExactSceneFieldHints()
    h.node = id
    h.capitalization = 1
    h.keyboard = keyboard
    h.returnkey = returnkey
    h.search = search
    return h
  }

  // This program has no keyboard, so each check names the language of the one it stands for.
  static let keyboard = Keyboard()
  static func installKeyboard() {
    let mode: @convention(block) (UIResponder) -> UITextInputMode? = { _ in keyboard }
    class_replaceMethod(
      UITextField.self, #selector(getter: UIResponder.textInputMode),
      imp_implementationWithBlock(mode), "@@:")
    // UIKit sends a field's changes through UIApplication, which this program does not have.
    let send: @convention(block) (UITextField, Selector, NSObject?, UIEvent?) -> Void = {
      field, action, target, _ in
      guard keyboard.sendsEdits else { return }
      if keyboard.splitsKey {
        keyboard.splitsKey = false
        field.undoManager!.endUndoGrouping()
        field.undoManager!.beginUndoGrouping()
      }
      target?.perform(action, with: field)
    }
    class_replaceMethod(
      UITextField.self, #selector(UIControl.sendAction(_:to:for:)),
      imp_implementationWithBlock(send), "v@::@@")
  }

  // UIKit asks before it inserts, marks or pastes. The harness follows the order it uses.
  static func limits(_ window: UIWindow, _ field: UITextField) {
    let host = SessionView(frame: window.bounds)
    window.addSubview(host)
    let snap = host.snapshot!
    let flags = SceneFlag.editable | SceneFlag.fieldPolicy | SceneFlag.fieldInput
    snap.nodes[1] = makeNode(1, flags: flags)
    snap.hints[1] = makeHints(1, keyboard: 0, returnkey: 0, search: 0)
    field.tag = 1
    host.views[1] = field
    host.addSubview(field)
    installEditor(host, field)
    func start(_ text: String, _ limit: Int, _ selection: NSRange? = nil) {
      snap.hints[1]!.max_length_plus_one = UInt32(limit + 1)
      host.forgetFieldLength(field)
      field.text = text
      field.selectedTextRange = field.textInputRange(
        selection ?? NSRange(location: text.utf16.count, length: 0))
      check(field.isFirstResponder || field.becomeFirstResponder(), "the field did not focus")
      field.undoManager?.removeAllActions()
      host.postedTexts.removeAll()
    }
    func report(_ change: () -> Void) {
      let (before, old) = (host.postedTexts.count, field.text)
      change()
      if before == host.postedTexts.count && old != field.text { host.edit(field) }
    }
    func type(_ text: String) {
      let range = field.textInputSelection!
      let marked = field.markedTextRange != nil
      report {
        if host.textField(field, shouldChangeCharactersIn: range, replacementString: text) {
          field.insertText(text)
        } else {
          check(!marked, "a composition must take every key")
        }
      }
    }
    func mark(_ text: String) {
      report {
        field.setMarkedText(text, selectedRange: NSRange(location: text.utf16.count, length: 0))
      }
    }
    func paste(_ text: String) -> NSRange {
      let end = host.textPasteConfigurationSupporting(
        field, performPasteOf: NSAttributedString(string: text), to: field.selectedTextRange!)
      if field.text != host.postedTexts.last?.1 { host.edit(field) }
      return NSRange(
        location: field.offset(from: field.beginningOfDocument, to: end.start),
        length: field.offset(from: end.start, to: end.end))
    }
    func posts(_ expected: [String], _ reason: String) {
      let posted = host.postedTexts.map { $0.1 }
      check(posted == expected && (expected.isEmpty || field.text == expected.last),
        "\(reason): \(posted), \(field.text ?? "")")
    }

    start("abcd", 4)
    type("x")
    posts([], "a key that does not fit must post nothing")
    check(field.undoManager?.canUndo == false, "a key that does not fit must leave no Undo step")
    start("a12z", 4, NSRange(location: 1, length: 2))
    type("x😀")
    posts(["axz"], "a replacement must keep the part that fits")
    start("abcd", 4, NSRange(location: 2, length: 1))
    type("😀")
    posts(["abd"], "a replacement must delete the selection even when no scalar fits")

    // Only a field that can refuse or shorten a paste takes it over from UIKit.
    start("abcd", 5, NSRange(location: 1, length: 2))
    host.fieldFace(1)
    check(field.pasteDelegate === host, "a limited field must insert its own paste")
    let pasted = paste("XYZW")
    posts(["aXYZd"], "a paste must keep the part that fits")
    check(pasted == NSRange(location: 1, length: 3), "report the pasted range")
    start("abcd", 4)
    check(paste("X").length == 0 && field.text == "abcd", "a full field must take no paste")
    // UIKit's own paste, then its Undo and Redo.
    func pasteAndUndo(
      _ limit: Int, _ pasted: String, _ reason: String, after change: () -> Void = {}
    ) {
      start("ab", limit)
      host.fieldFace(1)
      field.paste(itemProviders: [NSItemProvider(object: "XYZW" as NSString)])
      wait { field.text == pasted }
      RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.05))
      check(field.text == pasted, "\(reason): pasted \(field.text ?? "")")
      change()
      field.undoManager?.undo()
      check(field.text == "ab", "\(reason): Undo left \(field.text ?? "")")
      field.undoManager?.redo()
      check(field.text == pasted, "\(reason): Redo left \(field.text ?? "")")
    }
    pasteAndUndo(4, "abXY", "undo a paste that was cut")
    pasteAndUndo(9, "abXYZW", "undo a paste that fits")
    pasteAndUndo(4, "abXY", "undo a paste that made its field read-only") {
      snap.nodes[1] = makeNode(1, flags: flags | SceneFlag.fieldReadonly)
      host.fieldFace(1)
    }
    snap.nodes[1] = makeNode(1, flags: flags)
    snap.hints[1]!.max_length_plus_one = 0
    host.fieldFace(1)
    check(field.pasteDelegate == nil, "a field that takes every edit must keep UIKit's paste")
    start("abcd", 9)
    snap.hints[1]!.max_length_plus_one = 0
    snap.nodes[1] = makeNode(1, flags: flags | SceneFlag.fieldReadonly)
    host.fieldFace(1)
    check(field.pasteDelegate === host && paste("X").length == 0 && field.text == "abcd",
      "a read-only field must take no paste")
    snap.nodes[1] = makeNode(1, flags: flags)

    // The first key of a composition arrives before any mark, also in a full field.
    keyboard.language = "zh-Hans"
    start("ab", 2)
    check(
      host.textField(
        field, shouldChangeCharactersIn: field.textInputSelection!, replacementString: "n"),
      "a full field must let a composition start")
    // A Korean keyboard would replace the character before a key that was cut.
    keyboard.language = "ko-KR"
    start("가나", 2)
    type("ㄷ")
    check(field.text == "가나", "a full field must cut a letter that does not compose")
    type("ㄹ")
    check(field.text == "가나", "a full field must keep its last syllable")
    // A vowel takes the final consonant out of the syllable before it.
    start("", 2)
    for key in ["가", "난"] { type(key) }
    check(
      host.textField(
        field, shouldChangeCharactersIn: field.textInputSelection!, replacementString: "ㅏ"),
      "a full field must let a syllable change")
    // The Undo step of a real key is closed before UIKit reports the change.
    let undo = field.undoManager!
    RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.05))
    undo.groupsByEvent = false
    undo.beginUndoGrouping()
    keyboard.splitsKey = true
    field.replace(field.textInputRange(NSRange(location: 1, length: 1))!, withText: "나나")
    undo.endUndoGrouping()
    undo.groupsByEvent = true
    check(field.text == "가나" && host.postedTexts.last?.1 == "가나",
      "report the syllable that a cut key changed: \(host.postedTexts.map { $0.1 })")
    for (restore, text) in [(undo.undo, "가난"), (undo.redo, "가나")] {
      restore()
      // The second step follows on a later turn of the main queue.
      let settled = { field.text == text && host.postedTexts.last?.1 == text }
      wait(settled)
      check(settled(), "Undo and Redo must stop at a text that fits: \(field.text!), not \(text)")
    }
    keyboard.language = "en-US"

    for (original, candidate, limit, expected) in [
      ("ab", "nihao", 2, "ab"), ("ab", "😀", 2, "ab"), ("", "hello", 3, "hel"), ("a", "你好", 2, "a你"),
    ] {
      start(original, limit)
      mark(candidate)
      check(field.text == original + candidate && field.markedTextRange != nil,
        "keep the live mark")
      // Without its memory of the mark, the field cannot cut the text after the commit.
      host.forgetFieldLength(field)
      report { field.unmarkText() }
      check(field.text == expected && field.markedTextRange == nil && host.postedTexts.last?.1 == expected,
        "commit what fits of a composition: \(host.postedTexts.map { $0.1 }), \(field.text ?? "")")
      RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.05))
      field.undoManager?.undo()
      check(field.text == original, "Undo must remove a composition: \(field.text ?? "")")
      field.undoManager?.redo()
      check(field.text == expected, "Redo must return a composition: \(field.text ?? "")")
    }
    start("", 3)
    mark("nihao")
    type("你好啊吗")
    check(field.text == "你好啊" && field.markedTextRange == nil && host.postedTexts.last?.1 == "你好啊",
      "limit the text that replaces a composition")

    start("", 3)
    mark("hello")
    host.writeTextInput(1, field, "wxyz", from: nil, source: .assignment)
    RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.1))
    check(field.text == "wxyz", "keep a longer assignment after a composition")

    snap.hints[1]!.editor_events = 2
    start("", 3)
    mark("hello")
    report { field.unmarkText() }
    host.textInputDidChangeSelection(field)
    wait { !host.completions.isEmpty }
    check(host.completions == ["helhel"], "report the limited composition as completed")
    snap.hints[1]!.editor_events = 0

    snap.nodes[1] = makeNode(1, flags: SceneFlag.editable | SceneFlag.fieldPolicy | SceneFlag.fieldChange)
    start("", 3)
    field.setMarkedText("hello", selectedRange: NSRange(location: 5, length: 0))
    field.unmarkText()
    let owner = snap.shown(ExactSceneTarget(revision: 1, node: 1, generation: 1))
    host.changeDrafts[1] = FieldChangeDraft(original: "", owner: owner, capture: FieldCapture())
    host.textInputDidEnd(field)
    posts(["hel"], "limit the composition before the change event")
    snap.nodes[1] = makeNode(1, flags: flags)

    // UIKit makes the editor of a header search itself. It has none of our overrides.
    let own = UISearchTextField(frame: field.frame)
    own.tag = 1
    host.addSubview(own)
    host.views[1] = own
    snap.hints[1]!.max_length_plus_one = 2
    own.tokens = [UISearchToken(icon: nil, text: "Study"), UISearchToken(icon: nil, text: "Study")]
    host.postedTexts.removeAll()
    own.setMarkedText("hello", selectedRange: NSRange(location: 5, length: 0))
    host.edit(own)
    own.unmarkText()
    host.textInputDidEnd(own)
    check(own.text == "h" && host.postedTexts.last?.1 == "h",
      "limit a composition in an editor of UIKit when editing ends: \(own.text ?? "")")
    for (key, range, expected) in [("", NSRange(4..<5), ""), (" ", NSRange(5..<5), "h")] {
      own.text = ""
      own.setMarkedText("hello", selectedRange: NSRange(location: 5, length: 0))
      host.edit(own)
      own.unmarkText()
      let accepted = host.textField(own, shouldChangeCharactersIn: range, replacementString: key)
      check(!accepted && own.text == expected,
        "limit a composition in an editor of UIKit before the next edit: \(own.text ?? "")")
    }
    own.text = ""
    own.setMarkedText("hello", selectedRange: NSRange(location: 5, length: 0))
    host.edit(own)
    own.unmarkText()
    _ = host.textPasteConfigurationSupporting(
      own, performPasteOf: NSAttributedString(string: "X"),
      to: own.textInputRange(NSRange(location: 4, length: 1))!)
    check(own.text == "h",
      "limit a composition in an editor of UIKit before a paste: \(own.text ?? "")")
    check(own.tokens.count == 2, "maxlength removed a search token")

    // The limit can fall below the length of the text after the mark.
    snap.hints[1]!.max_length_plus_one = 10
    own.text = "end"
    own.selectedTextRange = own.textInputRange(NSRange(0..<0))
    own.setMarkedText("hello", selectedRange: NSRange(5..<5))
    host.edit(own)
    snap.hints[1]!.max_length_plus_one = 2
    own.unmarkText()
    let corrected = host.settleFieldRange(own, NSRange(0..<9))
    check(own.text == "end" && corrected == NSRange(0..<3),
      "limit a stale range to the remaining text: \(own.text ?? "") \(String(describing: corrected))")

    if let search = field as? UISearchTextField {
      host.views[1] = search
      search.frame = host.bounds.insetBy(dx: 8, dy: 100)
      search.tokens = own.tokens
      start("海辺", 3)
      host.selectRange([(67, 1), (68, 1), (69, 1), (70, 0), (71, 1), (72, 2), (73, 0)], [])
      check(search.text(in: search.selectedTextRange!) == "辺", "range included a token")
      host.selectEditorText(1)
      check(search.selectedTextRange == search.textualRange, "select all included tokens")
      let caret = search.caretRect(for: search.textualRange.start)
      let box = host.rangeFrame(1, 1, NSRange(location: 0, length: 0))
      check(box?.minX == search.convert(caret, to: host).minX, "caret before search tokens")
      host.writeTextInput(1, search, "語", from: nil, source: .assignment)
      check(search.tokens.count == 2 && search.text == "語", "writing the query removed tokens")
      search.selectedTextRange = search.textRange(
        from: search.positionOfToken(at: 0), to: search.endOfDocument)
      let result = host.textPasteConfigurationSupporting(
        search, performPasteOf: NSAttributedString(string: "abcd"), to: search.selectedTextRange!)
      check(search.text == "abc" && result == search.textualRange && search.tokens.count == 2,
        "paste counted the token prefix")
      snap.hints[1]!.editor_events = 2
      host.completions.removeAll()
      start("海", 3)
      mark("かな")
      report { search.unmarkText() }
      host.textInputDidChangeSelection(search)
      wait { !host.completions.isEmpty }
      check(host.completions == ["かな海かな"], "composition counted the token prefix")
    }
    host.removeFromSuperview()
  }

  static func main() {
    installKeyboard()
    let window = UIWindow(frame: CGRect(x: 0, y: 0, width: 390, height: 844))
    keyboard.sendsEdits = true
    limits(window, SessionView.PlatformTextField())
    limits(window, SessionView.PlatformSearchField())
    keyboard.sendsEdits = false
    for rtl in [false, true] {
      exercise(rtl)
      print("\(rtl ? "RTL" : "LTR") edits, drafts and adopted editors passed")
    }
    print("STANDALONE_SEARCH_SIM_PASSED")
  }

  static func exercise(_ rtl: Bool) {
    let window = UIWindow(frame: CGRect(x: 0, y: 0, width: 390, height: 844))
    let host = SessionView(frame: window.bounds)
    let direction: UISemanticContentAttribute = rtl ? .forceRightToLeft : .forceLeftToRight
    window.addSubview(host)
    let snap = host.snapshot!
    let baseFlags = SceneFlag.editable | SceneFlag.fieldPolicy | SceneFlag.fieldInput | SceneFlag.fieldComputed

    // Node 1: standalone input type="search" with enterkeyhint="done" (1) & inputmode="numeric" (2).
    snap.nodes[1] = makeNode(1, flags: baseFlags)
    snap.hints[1] = makeHints(1, keyboard: 2, returnkey: 1, search: 1)
    snap.setPlaceholder(1, "Search foods")
    snap.texts[1] = ""

    let t1 = selectedViewType(host, snap.nodes[1]!)
    check(
      t1 == SessionView.PlatformSearchField.self,
      "standalone search input must select PlatformSearchField even with done/numeric overrides")
    let searchField = (t1!.init() as! UITextField)
    searchField.frame = CGRect(x: 24, y: 60, width: 340, height: 44)
    searchField.semanticContentAttribute = direction
    searchField.tag = 1
    host.views[1] = searchField
    host.addSubview(searchField)
    installEditor(host, searchField)
    searchField.font = .systemFont(ofSize: 29)
    searchField.adjustsFontForContentSizeCategory = false
    host.fieldFace(1)
    check(
      searchField.font == host.platformFont(1) && searchField.adjustsFontForContentSizeCategory,
      "standalone search must follow the scene font even when header search is linked")
    searchField.layoutIfNeeded()

    check(
      searchField is UISearchTextField,
      "standalone search input must mount a UISearchTextField")
    check(
      searchField.leftView != nil,
      "standalone UISearchTextField must expose the leading magnifier leftView")
    check(
      searchField.clearButtonMode != .never,
      "standalone UISearchTextField must keep the clear button enabled")
    check(
      searchField.keyboardType == .numberPad && searchField.returnKeyType == .done,
      "inputmode/enterkeyhint overrides must apply to the mounted UISearchTextField")
    check(
      searchField.placeholder == "Search foods",
      "standalone UISearchTextField must apply its placeholder")

    check(searchField.effectiveUserInterfaceLayoutDirection == (rtl ? .rightToLeft : .leftToRight),
      "wrong search editor direction")
    #if !UNPADDED
    var edges = ExactSceneFieldInsets()
    edges.node = 1
    edges.top = 6
    edges.right = 12
    edges.bottom = 8
    edges.left = 16
    snap.insets[1] = edges
    host.fieldFace(1)
    searchField.layoutIfNeeded()

    let base = UISearchTextField(frame: searchField.frame)
    base.semanticContentAttribute = direction
    base.font = searchField.font
    base.placeholder = searchField.placeholder
    host.addSubview(base)
    base.layoutIfNeeded()
    let bounds = base.bounds
    func magnifier(_ field: UITextField) -> CGRect {
      rtl ? field.rightViewRect(forBounds: bounds) : field.leftViewRect(forBounds: bounds)
    }
    func leading(_ rect: CGRect) -> CGFloat { rtl ? rect.maxX : rect.minX }
    func trailing(_ rect: CGRect) -> CGFloat { rtl ? rect.minX : rect.maxX }
    let shift: CGFloat = rtl ? -12 : 16
    func checkShift(_ name: String, _ measure: (UITextField) -> CGRect) {
      let start = leading(measure(base))
      let end = leading(measure(searchField))
      print("\(rtl ? "RTL" : "LTR") \(name) \(start) -> \(end)")
      check(abs(end - start - shift) < 0.5, "InsetSearchTextField \(name) shift")
    }
    checkShift("magnifier rect", magnifier)
    checkShift("magnifier frame") { $0.leftView!.frame }
    checkShift("text") { $0.textRect(forBounds: bounds) }
    checkShift("editing") { $0.editingRect(forBounds: bounds) }
    checkShift("placeholder") { $0.placeholderRect(forBounds: bounds) }
    let before = trailing(base.clearButtonRect(forBounds: bounds))
    let after = trailing(searchField.clearButtonRect(forBounds: bounds))
    print("clear \(before) -> \(after)")
    check(abs(after - before - (rtl ? 16 : -12)) < 0.5, "clear button shift")
    func gap(_ field: UITextField) -> CGFloat {
      abs(leading(field.textRect(forBounds: bounds)) - trailing(magnifier(field)))
    }
    print("gap \(gap(base)) -> \(gap(searchField))")
    check(abs(gap(searchField) - gap(base)) < 0.5, "magnifier to text gap changed")

    snap.insets.removeValue(forKey: 1)
    host.fieldFace(1)
    searchField.layoutIfNeeded()
    check(near(searchField.textRect(forBounds: bounds), base.textRect(forBounds: bounds)),
      "clearing insets must restore the text rectangle")
    check(near(searchField.leftView!.frame, base.leftView!.frame),
      "clearing insets must restore the magnifier frame")
    base.removeFromSuperview()
    #endif

    // Controlled edits and clearing on the standalone UISearchTextField.
    check(
      searchField.delegate === host,
      "installField must wire SessionView as delegate on standalone UISearchTextField")
    check(
      searchField.actions(forTarget: host, forControlEvent: .editingChanged)?.contains("edit:")
        == true,
      "installField must register edit(_:) for .editingChanged on standalone UISearchTextField")
    host.postedTexts.removeAll()
    searchField.text = "apple"
    host.edit(searchField)
    check(
      host.postedTexts.last?.0 == 1 && host.postedTexts.last?.1 == "apple",
      "typing in standalone UISearchTextField must post controlled edit")
    snap.texts[1] = "apple"
    host.fieldFace(1)
    host.settleFields()
    check(searchField.text == "apple", "controlled echo must preserve typed text")

    check(
      host.textFieldShouldClear(searchField),
      "editable standalone UISearchTextField must permit clear button")
    searchField.text = ""
    host.edit(searchField)
    check(
      host.postedTexts.last?.0 == 1 && host.postedTexts.last?.1 == "",
      "clearing standalone UISearchTextField must post empty edit")
    snap.texts[1] = ""
    host.fieldFace(1)
    host.settleFields()
    check((searchField.text ?? "").isEmpty, "controlled clear echo must empty text")

    snap.nodes[1] = makeNode(1, flags: baseFlags | SceneFlag.fieldReadonly)
    check(
      !host.textFieldShouldClear(searchField),
      "readonly standalone UISearchTextField must refuse clear button")
    snap.nodes[1] = makeNode(1, flags: baseFlags | SceneFlag.disabled)
    check(!host.textFieldShouldClear(searchField), "a disabled field must refuse clear")
    snap.nodes[1] = makeNode(1, flags: baseFlags)
    snap.inertIds.insert(1)
    check(!host.textFieldShouldClear(searchField), "an inert field must refuse clear")
    snap.inertIds.remove(1)

    // Node 2: input type="text" with enterkeyhint="search" (4) & inputmode="search" (7).
    snap.nodes[2] = makeNode(2, flags: baseFlags)
    snap.hints[2] = makeHints(2, keyboard: 7, returnkey: 4, search: 0)
    let t2 = selectedViewType(host, snap.nodes[2]!)
    check(
      t2 == SessionView.PlatformTextField.self,
      "input type=text with search keyboard/return hints must stay PlatformTextField")
    let textField = (t2!.init() as! UITextField)
    textField.semanticContentAttribute = direction
    textField.tag = 2
    host.views[2] = textField
    host.addSubview(textField)
    installEditor(host, textField)
    host.fieldFace(2)
    check(
      !(textField is UISearchTextField),
      "input type=text with search traits must not mount UISearchTextField")
    check(
      textField.keyboardType == .webSearch && textField.returnKeyType == .search,
      "input type=text still receives webSearch keyboard and search return key")

    // Node 3: input type="search" with appearance="none" (SceneFlag.fieldBare).
    let bareFlags = baseFlags | SceneFlag.fieldBare
    snap.nodes[3] = makeNode(3, flags: bareFlags)
    snap.hints[3] = makeHints(3, keyboard: 7, returnkey: 4, search: 1)
    let t3 = selectedViewType(host, snap.nodes[3]!)
    check(
      t3 == SessionView.PlatformTextField.self,
      "appearance=none search input must stay PlatformTextField")

    func updateEditor(_ id: UInt32) -> UITextField {
      let old = host.views[id] as! UITextField
      let next = selectedViewType(host, snap.nodes[id]!)!
      if type(of: old) == next { return old }
      host.retireField(id, old)
      old.removeFromSuperview()
      let field = next.init() as! UITextField
      field.semanticContentAttribute = direction
      field.tag = Int(id)
      host.views[id] = field
      host.addSubview(field)
      installEditor(host, field)
      host.fieldFace(id)
      var gates = Set<UInt32>()
      var geometry: [UInt32] = []
      var replaced: [UInt32] = []
      finishFieldSwap(host, old, id, &gates, &geometry, &replaced)
      check(gates == [id] && geometry == [id] && replaced == [id],
        "a replaced editor must refresh its frame, placement and gates")
      return field
    }
    check(tracksFieldSwaps(host), "the applier must track editor replacements")
    snap.hints[2]!.search = 1
    snap.nodes[2]!.flags &= ~SceneFlag.fieldComputed
    textField.setMarkedText("draft", selectedRange: NSRange(location: 5, length: 0))
    check(textField.markedTextRange != nil && updateEditor(2) === textField,
      "a type change must leave active composition alone")
    textField.unmarkText()
    textField.text = "local edit"
    let swapped = updateEditor(2)
    check(swapped is UISearchTextField && swapped.text == "local edit",
      "a field without a value binding must keep its draft")
    snap.nodes[2]!.flags = baseFlags
    snap.texts[2] = "scene value"
    snap.hints[2]!.search = 0
    let bound = updateEditor(2)
    check(!(bound is UISearchTextField) && bound.text == "scene value",
      "a bound field must use the scene value")
    bound.isSecureTextEntry = true
    bound.text = "private"
    snap.nodes[2]!.flags &= ~SceneFlag.fieldComputed
    snap.hints[2]!.search = 1
    let secure = updateEditor(2)
    check(secure is UISearchTextField && secure.text?.isEmpty != false,
      "a secure draft must stay out of the search editor")

    // Node 4: navigation-bar-adopted UISearchController editor stays untouched.
    let sc = UISearchController(searchResultsController: nil)
    let navEditor = sc.searchBar.searchTextField
    markNativeSearchField(navEditor)
    snap.nodes[4] = makeNode(4, flags: baseFlags)
    snap.hints[4] = makeHints(4, keyboard: 7, returnkey: 4, search: 1)
    host.views[4] = navEditor
    let headerFont = UIFont.systemFont(ofSize: 23)
    navEditor.font = headerFont
    navEditor.adjustsFontForContentSizeCategory = false
    host.fieldFace(4)
    check(
      navEditor.font == headerFont && !navEditor.adjustsFontForContentSizeCategory,
      "the header editor must keep its own font and scaling")
    snap.hints[4]!.search = 0
    check(updateEditor(4) === navEditor, "the search controller must retain its editor")

    snap.nodes[5] = makeNode(5, flags: baseFlags)
    snap.hints[5] = makeHints(5, keyboard: 7, returnkey: 4, search: 1)
    host.adoptedPromptFields.insert(5)
    let alert = UIAlertController(title: nil, message: nil, preferredStyle: .alert)
    alert.addTextField()
    for prompt in [alert.textFields!.first!, UITextField()] {
      host.views[5] = prompt
      check(updateEditor(5) === prompt, "a prompt must retain its adopted editor")
    }
    _ = window
  }
}
"#;

#[test]
#[ignore = "runs its harness on a dedicated iOS simulator"]
fn standalone_search_field_mounts_uisearchtextfield_with_padding_and_controlled_edits() {
    let swift = root().join("apple/swift");
    let tmp = tempfile::tempdir().unwrap();
    let header = tmp.path().join("Scene.h");
    let scene = tmp.path().join("Scene.swift");
    let hooks = tmp.path().join("SearchHooks.swift");
    let harness = tmp.path().join("Harness.swift");
    fs::write(&header, exact_scene::NATIVE_C_HEADER).unwrap();
    fs::write(&scene, exact_scene::NATIVE_SWIFT).unwrap();
    fs::write(&harness, HARNESS_SWIFT).unwrap();
    let compile = |label: &str, padded: bool, mutation: Option<(&str, &str)>| {
        let mut defines = vec![
            "FIELD",
            "NATIVE_HINTS",
            "FIELD_POLICY",
            "FIELD_INPUT",
            "FIELD_CHANGE",
            "CAPTURED_SHOWN",
        ];
        let mut source = exact_apple_tool::build::standalone_search_hooks(padded);
        source.push_str(include_str!("../../controls/FieldLength.swift"));
        source.push_str(include_str!("../../controls/FieldLimit.swift"));
        source.push_str(include_str!("../../controls/FieldPaste.swift"));
        source.push_str(include_str!("../../controls/FieldCompletionReturn.swift"));
        source.push_str(include_str!("../../swift/CompositionEnd.swift"));
        source.push_str(include_str!("../../search/SearchField.swift"));
        let (offsets, _) = include_str!("../../search/SearchTokens.swift")
            .split_once("@MainActor func searchQueryRange")
            .unwrap();
        source.push_str(offsets);
        source.push_str(include_str!("../../swift/SelectEditorText.swift"));
        source.push_str(include_str!("../../swift/FieldRangeUIKit.swift"));
        source.push_str(include_str!("../../swift/RangeFrames.swift"));
        let field = swift.join("Field.swift");
        let font = root().join("apple/search/SearchFont.swift");
        let insets = swift.join("InsetTextField.swift");
        let mut files: Vec<&Path> = vec![&scene, &field, &font, &hooks, &harness];
        if padded {
            files.push(&insets);
            source.push_str(include_str!("../../search/InsetSearchTextField.swift"));
        } else {
            defines.push("UNPADDED");
        }
        if let Some((from, to)) = mutation {
            assert_eq!(source.matches(from).count(), 1, "{label}");
            source = source.replacen(from, to, 1);
        }
        fs::write(&hooks, source).unwrap();
        let bin = tmp.path().join(label);
        compile_swift(&header, &files, &defines, &bin);
        bin
    };
    let padded = compile("padded", true, None);
    let plain = compile("plain", false, None);
    let seeds = [
        (
            compile(
                "mark",
                false,
                Some((
                    "    guard kept.utf16.count < text.utf16.count else { return }\n",
                    "    return;\n",
                )),
            ),
            "commit what fits of a composition",
        ),
        (
            compile(
                "settle",
                false,
                Some((
                    "guard case .inserting(_, _, nil)",
                    "guard false, case .inserting(_, _, nil)",
                )),
            ),
            "limit a composition in an editor of UIKit when editing ends",
        ),
        (
            compile(
                "next",
                false,
                Some((
                    "if let corrected = settleFieldRange(input, range)",
                    "if false, let corrected = settleFieldRange(input, range)",
                )),
            ),
            "limit a composition in an editor of UIKit before the next edit",
        ),
        (
            compile(
                "pasted",
                false,
                Some((
                    "let corrected = settleFieldRange(input, proposed)",
                    "let corrected: NSRange? = nil",
                )),
            ),
            "limit a composition in an editor of UIKit before a paste",
        ),
        (
            compile(
                "syllable",
                false,
                Some(("return left != before", "return !kept.isEmpty")),
            ),
            "report the syllable that a cut key changed",
        ),
        (
            compile(
                "steps",
                false,
                Some(("if back ? undo.canUndo : undo.canRedo {", "if false {")),
            ),
            "Undo and Redo must stop at a text that fits",
        ),
        (
            compile(
                "key",
                false,
                Some((
                    "text.utf16.count == 1, mayCompose(input, refused: refused)",
                    "true",
                )),
            ),
            "a key that does not fit must leave no Undo step",
        ),
        (
            compile(
                "paste",
                false,
                Some((
                    "fitting(value, $0.units -",
                    "fitting(value, 99 + $0.units -",
                )),
            ),
            "a paste must keep the part that fits",
        ),
        (
            compile("undo", false, Some((" || lengthLimit(input) != nil", ""))),
            "a limited field must insert its own paste",
        ),
        (
            compile(
                "restore",
                false,
                Some(("$0.isUndoing || $0.isRedoing", "$0.isRedoing")),
            ),
            "undo a paste that made its field read-only",
        ),
        (
            compile("readonly", false, Some(("!permitsEdit(flags) || ", ""))),
            "a read-only field must take no paste",
        ),
        (
            compile(
                "selection",
                false,
                Some(("!kept.isEmpty || range.length > 0", "!kept.isEmpty")),
            ),
            "a replacement must delete the selection",
        ),
        (
            compile(
                "commit",
                false,
                Some((
                    "guard kept.utf16.count < inserted.length, let target",
                    "guard false, let target",
                )),
            ),
            "a full field must cut a letter that does not compose",
        ),
        (
            compile("hint", true, Some(("r.search != 0", "false"))),
            "must select PlatformSearchField",
        ),
        (
            compile(
                "insets",
                true,
                Some(("guard !insetting, contentInsets != .zero", "guard false")),
            ),
            "InsetSearchTextField magnifier rect shift",
        ),
        (
            compile(
                "draft",
                false,
                Some(("field.text = old.text", "field.text = nil")),
            ),
            "must keep its draft",
        ),
    ];
    let mut sim = Simulator::named(&format!("standalone-search-{}", std::process::id())).unwrap();
    for bin in [padded, plain] {
        let res = sim.run_probe(&bin).unwrap();
        let stdout = String::from_utf8_lossy(&res.stdout);
        let stderr = String::from_utf8_lossy(&res.stderr);
        assert!(
            res.status.success() && stdout.contains("STANDALONE_SEARCH_SIM_PASSED"),
            "{bin:?} failed: {:?}\n{stdout}\n{stderr}",
            res.status
        );
        eprintln!("{bin:?}\n{stdout}");
    }
    for (bin, reason) in seeds {
        let res = sim.run_probe(&bin).unwrap();
        let stderr = String::from_utf8_lossy(&res.stderr);
        assert!(
            !res.status.success() && stderr.contains(reason),
            "{bin:?}: {stderr}"
        );
        eprintln!("Rejected {bin:?} for {reason}");
    }
    sim.delete().unwrap();
}
