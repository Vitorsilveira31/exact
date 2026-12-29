import Foundation
import UIKit

func exact_snapshot_side_text(
  _ raw: UnsafeRawPointer?, _ table: UInt32, _ id: UInt64, _ count: UnsafeMutablePointer<Int>?
) -> UnsafePointer<UInt8>? {
  count?.pointee = 0
  return nil
}
func exact_session_native_decision(
  _ session: UnsafeMutableRawPointer?, _ out: UnsafeMutablePointer<ExactSceneNativeDecision>?
) -> Bool {
  guard let session, let out else { return false }
  let bridge = Unmanaged<DialogCommandBridge>.fromOpaque(session).takeUnretainedValue()
  guard let decision = bridge.nextDecision else { return false }
  bridge.nextDecision = nil
  out.pointee = decision
  return true
}
func stringBytes(_ read: (UnsafeMutablePointer<Int>) -> UnsafePointer<UInt8>?) -> String {
  "Dialog"
}

final class DialogCommandBridge {
  var queued: [(UInt32, Bool)] = []
  var popovers: [(UInt32, UInt32, UInt32, UInt32, UInt32)] = []
  var stacks: [[UInt32]] = []
  var nextDecision: ExactSceneNativeDecision?
}

func takeDialogCommands(
  _ session: UnsafeMutableRawPointer,
  _ ack: UnsafeMutablePointer<ExactSceneAcknowledgement>,
  _ ctx: UnsafeMutableRawPointer?,
  _ recv:
    @convention(c) (
      UnsafeMutableRawPointer?, UInt32, UInt32, UInt32, UInt32, UInt32, UnsafePointer<Double>?
    ) -> Void
) -> Bool {
  let bridge = Unmanaged<DialogCommandBridge>.fromOpaque(session).takeUnretainedValue()
  let items = bridge.queued
  bridge.queued.removeAll()
  for (node, opens) in items { recv(ctx, node, opens ? 1 : 2, 0, 0, 0, nil) }
  for (node, code, generation, source, mount) in bridge.popovers {
    recv(ctx, node, code, generation, source, mount, nil)
  }
  bridge.popovers.removeAll()
  return true
}

@MainActor func closeHeaderSearch(_ host: SessionView, _ id: UInt32) -> Bool { false }
func publishDialogStack(
  _ session: UnsafeMutableRawPointer, _ ptr: UnsafePointer<UInt32>?, _ count: Int
) {
  let bridge = Unmanaged<DialogCommandBridge>.fromOpaque(session).takeUnretainedValue()
  if let ptr, count > 0 {
    bridge.stacks.append(Array(UnsafeBufferPointer(start: ptr, count: count)))
  } else {
    bridge.stacks.append([])
  }
}

final class SceneContent: UIView { weak var host: SessionView? }

final class Snapshot {
  let raw = UnsafeMutableRawPointer.allocate(byteCount: 1, alignment: 1)
  deinit { raw.deallocate() }
  var header = ExactSceneHeader()
  var all: [UInt32] = []
  var dialogs: [UInt32: ExactSceneDialog] = [:]
  var parts: [UInt32: ExactSceneDialogPart] = [:]
  var invocations: [UInt32: ExactSceneInvocation] = [:]
  var nodes: [UInt32: ExactSceneNode] = [:]
  var names: [UInt32: String] = [:]
  var parents: [UInt32: Int64] = [:]
  var paint: [UInt32: ExactScenePaint] = [:]
  func parent(_ id: UInt32) -> Int64 { parents[id] ?? -1 }
  func subtree(_ roots: [UInt32]) -> [UInt32] { [] }
  func node(_ id: UInt32) -> ExactSceneNode? { nodes[id] }
  func name(_ id: UInt32) -> String { names[id] ?? "Sheet" }
  func text(_ id: UInt32) -> String { "" }
  func inert(_ id: UInt32) -> Bool { false }
  func nativeTarget(_ id: UInt32) -> NativeTarget? {
    nodes[id].map {
      NativeTarget(
        target: ExactSceneTarget(revision: header.revision, node: id, generation: $0.generation))
    }
  }
  func row<T>(_ id: UInt32, _ table: SceneTable) -> T? {
    switch table {
    case .dialog: return dialogs[id] as? T
    case .dialogpart: return parts[id] as? T
    case .invocation: return invocations[id] as? T
    case .paint: return paint[id] as? T
    case .paintorder, .nativeviewdata, .authored, .cliprect: return nil
    }
  }
}

@MainActor func dialogPanelMode(_ host: SessionView?, _ id: UInt32, _ modal: Bool?) -> Bool {
  guard let modal else { return host?.panels.contains(id) == true }
  if modal { host?.panels.insert(id) } else { host?.panels.remove(id) }
  return true
}

final class SessionView: UIView {
  var panels = Set<UInt32>()
  var session: UnsafeMutableRawPointer?
  var snapshot: Snapshot? = Snapshot()
  var views: [UInt32: UIView] = [:]
  var departingLayers = Set<CALayer>()
  var events: [(UInt32, SceneNativeEvent)] = []
  var lastClose: ExactSceneTarget?
  lazy var dialogues = DialogHost(self)
  func worked(_ kind: String, _ id: UInt32) {}
  func refuse(_ msg: String) {}
  @discardableResult func nativeInput(
    _ input: NativeTarget, _ kind: SceneNativeEvent, request: UInt64 = 0, value: String = "",
    reportError: Bool = true
  ) -> Bool {
    if kind == .close { lastClose = input.target }
    events.append((input.target.node, kind))
    return true
  }
}

extension DialogHost {
  func installDefault(
    _ part: ExactSceneDialogPart, _ action: UIAlertAction, on alert: UIAlertController
  ) {}
  func allowsRetiredAlertHandler() -> Bool { false }
  func auditDialogDetached(_ host: SessionView) {}
  func auditDialogInnerCover(_ content: SceneContent) {}
  func auditDialogFocus(_ phase: String, _ labels: [String]) {}
}
