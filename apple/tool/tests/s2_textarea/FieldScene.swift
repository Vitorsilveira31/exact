import Foundation
import UIKit

func drawsItsOwnText(_ view: UIView) -> Bool { view is UITextField || view is UITextView }

// The snapshot double keeps placeholder strings in Swift, outside the C byte buffer.
func stringBytes(_ read: (()) -> String) -> String { read(()) }
func exact_snapshot_side_text(_ snapshot: Snapshot, _ table: UInt32, _ node: UInt64, _: ())
  -> String
{
  precondition(table == SceneTable.fieldhints.rawValue)
  return snapshot.placeholders[UInt32(node)] ?? ""
}

extension ExactSceneNode {
  init(node: UInt32, generation: UInt32, flags: UInt32) {
    self.init()
    self.node = node
    self.generation = generation
    kind = SceneKind.field.rawValue
    self.flags = flags
  }
}

typealias MarkdownTextAreaBase = GrowingTextArea

final class ShownAuthority {
  let raw = OpaquePointer(bitPattern: 0x100)!
}
struct ShownTarget {
  var target: ExactSceneTarget
  let authority = ShownAuthority()
}
struct NativeTarget {
  let target: ExactSceneTarget
}
struct FieldCapture {
  var isSecure = false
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
// The session double consumes each pending edit in runPosted, before settlement.
func exact_session_field_edit_queued(_: UnsafeMutableRawPointer, _: UInt32, _: UInt32) -> Bool {
  false
}

@MainActor
func postFieldText(
  _ session: UnsafeMutableRawPointer, _ target: UnsafePointer<ExactSceneTarget>,
  _ identity: OpaquePointer, _ bytes: UnsafePointer<UInt8>?, _ count: Int,
  _ capture: FieldCapture, _ queued: UnsafeMutablePointer<Bool>
) -> Bool {
  let text =
    bytes.map { String(decoding: UnsafeBufferPointer(start: $0, count: count), as: UTF8.self) }
    ?? ""
  let host = Unmanaged<SessionView>.fromOpaque(session).takeUnretainedValue()
  precondition(host.pending == nil)
  host.pending = (target.pointee, text, .input)
  queued.pointee = true
  return true
}

@MainActor
func searchKeyboardDefaults(
  _ field: UITextField, _ keyboard: inout UIKeyboardType,
  _ correction: inout UITextAutocorrectionType
) {}
final class Snapshot {
  var extent: ExactSceneScrollExtent?
  var hintReads = 0
  var raw: Snapshot { self }
  var header = ExactSceneHeader()
  var nodes: [UInt32: ExactSceneNode] = [:]
  var texts: [UInt32: String] = [:]
  var fonts: [UInt32: Float] = [:]
  var styles: [UInt32: ExactSceneTextStyle] = [:]
  var colours: [UInt32: ExactSceneTextColour] = [:]
  var insets: [UInt32: ExactSceneFieldInsets] = [:]
  var hints: [UInt32: ExactSceneFieldHints] = [:]
  var placeholders: [UInt32: String] = [:]
  var inertIds = Set<UInt32>()

  init() {
    header.revision = 17
    header.generation = 1
    for id: UInt32 in [1, 2, 3] {
      var row = ExactSceneFieldHints()
      row.node = id
      row.capitalization = 1
      row.returnkey = 1
      hints[id] = row
    }
  }

  func setDirection(_ id: UInt32, rtl: Bool) {
    if rtl {
      nodes[id]!.flags |= SceneFlag.layoutRtl
    } else {
      nodes[id]!.flags &= ~SceneFlag.layoutRtl
    }
    var row = ExactSceneTextStyle()
    row.node = id
    row.direction = (rtl ? SceneKernelDirection.rtl : .ltr).rawValue + 1
    if rtl { row.alignment = SceneKernelTextAlign.right.rawValue + 1 }
    styles[id] = row
  }

  var nodeReads = 0
  func node(_ id: UInt32) -> ExactSceneNode? {
    nodeReads += 1
    return nodes[id]
  }
  func node(_ id: Int64) -> ExactSceneNode? { UInt32(exactly: id).flatMap { nodes[$0] } }
  func parent<T>(_ id: T) -> Int64 { -1 }
  func displayNone(_ id: UInt32) -> Bool { false }
  func text(_ id: UInt32) -> String { texts[id] ?? "" }
  func font(_ id: UInt32) -> Float? { fonts[id] }
  func inert(_ id: UInt32) -> Bool { inertIds.contains(id) }
  func acceptsTarget(_ id: UInt32, generation: UInt32) -> Bool {
    !inert(id) && node(id)?.generation == generation
  }
  func shown(_ target: ExactSceneTarget) -> ShownTarget? { ShownTarget(target: target) }
  func nativeTarget(_ id: UInt32) -> NativeTarget? {
    nodes[id].map {
      NativeTarget(
        target: ExactSceneTarget(revision: header.revision, node: id, generation: $0.generation))
    }
  }
  func row<T>(_ id: UInt32, _ table: SceneTable) -> T? {
    switch table {
    case .scrollextent: return extent?.node == id ? extent as? T : nil
    case .chromeitem: return ExactSceneChromeItem() as? T
    case .fieldhints:
      hintReads += 1
      return hints[id] as? T
    case .textcolour: return colours[id] as? T
    case .fieldinsets: return insets[id] as? T
    case .textstyle: return styles[id] as? T
    default: return nil
    }
  }
}
