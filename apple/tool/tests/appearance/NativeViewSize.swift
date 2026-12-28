#if canImport(UIKit)
  import UIKit
#else
  import AppKit
#endif

let exactModule: ExactModule.Type = SizeModule.self

final class SizeModule: ExactModule {
  /// The events of the first word after its view is gone.
  var retired: ExactNativeEvents?
  /// The distance from the top of the text to its own baseline.
  var textBaseline: CGFloat = 0
  /// The two views that report in one turn.
  fileprivate var busy: [BusyPanel] = []
  private var passed: Set<ObjectIdentifier> = []

  override class var views: [String: ExactNativeFactory] {
    [
      "measured-panel": ExactNativeFactory(for: SizeModule.self) { module, _, events in
        MeasuredPanel(module, events)
      },
      "split-word": ExactNativeFactory(for: SizeModule.self) { module, props, events in
        SplitWord(module, props["phase"]!, events)
      },
      "busy-panel": ExactNativeFactory(for: SizeModule.self) { module, _, events in
        BusyPanel(module, events)
      },
    ]
  }

  /// A refused revision mounts its views again, and each kind of check counts once.
  func pass(_ view: CheckedView, _ events: ExactNativeEvents) {
    passed.insert(ObjectIdentifier(type(of: view)))
    guard passed.count == 3 else { return }
    events.message("visible")
    #if canImport(UIKit)
      let dir = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
      try? "visible".write(
        to: dir.appendingPathComponent("result"), atomically: true, encoding: .utf8)
    #endif
  }
}

/// Runs `check` over and over until it answers true. A driver's deadline ends a check that fails.
@MainActor
class CheckedView: ExactNativeInstance {
  let module: SizeModule
  let child = ExactNativeView()
  private var ticket: ExactTicket?
  override var view: ExactNativeView { child }

  init(_ module: SizeModule, _ events: ExactNativeEvents) {
    self.module = module
    super.init(events: events)
  }

  func poll() {
    ticket = module.context.after(10) { [weak self] in
      guard let self else { return }
      if self.check() { self.module.pass(self, self.events) } else { self.poll() }
    }
  }

  func check() -> Bool { true }
  override func destroy() { ticket?.stop() }

  var session: SessionView? {
    var owner = child.superview
    while let next = owner, !(next is SessionView) { owner = next.superview }
    return owner as? SessionView
  }
}

final class MeasuredPanel: CheckedView {
  private let first = CGSize(width: 61, height: 28)
  private let second = CGSize(width: 73, height: 32)
  private var step = 0

  override init(_ module: SizeModule, _ events: ExactNativeEvents) {
    super.init(module, events)
    events.intrinsicSize(CGSize(width: 35, height: 10))
    events.intrinsicSize(first)
    events.intrinsicSize(CGSize(width: 0, height: 28))
    poll()
  }

  override func check() -> Bool {
    guard let box = child.superview as? SceneNativeViewContainer, box.window != nil else {
      return false
    }
    #if canImport(UIKit)
      box.layoutIfNeeded()
    #else
      box.layoutSubtreeIfNeeded()
    #endif
    let sizes = [first, second, .zero, first]
    guard child.bounds.size == box.bounds.size, child.bounds.size == sizes[step] else {
      return false
    }
    step += 1
    if step < sizes.count { events.intrinsicSize(sizes[step]) }
    return step == sizes.count
  }
}

/// Two of these report new sizes in one turn while the revision moves. The first one drives.
final class BusyPanel: CheckedView {
  private var size = CGSize(width: 20, height: 10)
  private var round = 0

  override init(_ module: SizeModule, _ events: ExactNativeEvents) {
    super.init(module, events)
    module.busy.append(self)
    report(size)
    poll()
  }

  override func destroy() {
    super.destroy()
    module.busy.removeAll { $0 === self }
  }

  private func report(_ size: CGSize) {
    self.size = size
    events.intrinsicSize(size)
  }

  override func check() -> Bool {
    guard module.busy.count == 2, module.busy[0] === self, let session,
      module.busy.allSatisfy({ panel in
        session.views.values.contains {
          ($0 as? SceneNativeViewContainer)?.instance === panel && $0.bounds.size == panel.size
        }
      })
    else { return false }
    round += 1
    let other = module.busy[1]
    let next = CGSize(width: 20 + 10 * round, height: 10)
    switch round {
    case 1:
      // The message changes the screen between the turn's start and its sizes.
      events.message("busy 1")
      report(next)
      other.report(next)
    case 2:
      // The first message starts a revision while the size still waits behind the second.
      report(next)
      other.report(next)
      events.message("busy 2")
      events.message("busy 3")
    case 3:
      // An engine on its own thread finishes a revision between the two reports.
      report(next)
      DispatchQueue.main.async { Thread.sleep(forTimeInterval: 0.1) }
      other.report(next)
    default: return true
    }
    return false
  }
}

/// A word whose baseline moves while its size stays 64 by 48. The row lines it up with a second
/// view, whose baseline is 20 below its top, and with a text.
final class SplitWord: CheckedView {
  private static let size = CGSize(width: 64, height: 48)
  private let phase: String
  private var step = 0

  init(_ module: SizeModule, _ phase: String, _ events: ExactNativeEvents) {
    self.phase = phase
    super.init(module, events)
    switch phase {
    case "beside":
      events.intrinsicSize(CGSize(width: 30, height: 30), firstBaseline: 20)
      return
    case "first": events.intrinsicSize(Self.size)
    case "second": events.intrinsicSize(Self.size, firstBaseline: 25.08)
    default: events.intrinsicSize(Self.size, firstBaseline: 30.36)
    }
    poll()
  }

  // The host replaces a view that refuses its props. The report of the refused one must not count.
  override func setProps(_ props: [String: String]) throws {
    events.intrinsicSize(Self.size, firstBaseline: 5)
    throw CocoaError(.userCancelled)
  }

  override func destroy() {
    super.destroy()
    if phase == "first" { module.retired = events }
  }

  /// Whether the row puts the baseline of this view on those of the other view and the text.
  private func rowUses(_ baseline: CGFloat) -> Bool {
    guard let session, let scene = session.snapshot, child.bounds.size == Self.size else {
      return false
    }
    func top(_ matches: (UInt32) -> Bool) -> CGFloat? {
      session.views.first { matches($0.key) }.map {
        $0.value.convert($0.value.bounds, to: session).minY
          - child.convert(child.bounds, to: session).minY
      }
    }
    func isBeside(_ id: UInt32) -> Bool {
      let word = (session.views[id] as? SceneNativeViewContainer)?.instance as? SplitWord
      return word?.phase == "beside"
    }
    guard let beside = top(isBeside), let text = top({ scene.text($0) == "べる" }),
      abs(beside - (baseline - 20)) < 0.51
    else { return false }
    if module.textBaseline == 0 { module.textBaseline = baseline - text }
    return abs(text - (baseline - module.textBaseline)) < 0.51
  }

  override func check() -> Bool {
    let baselines: [CGFloat] =
      switch phase {
      case "first": [48, 25.08, 30.36, 25.08, 48, 30.36]
      case "second": [25.08, 25.08]
      default: [30.36]
      }
    guard step < baselines.count, rowUses(baselines[step]) else { return false }
    step += 1
    switch (phase, step) {
    case ("first", 1), ("first", 2), ("first", 5):
      events.intrinsicSize(Self.size, firstBaseline: baselines[step])
    case ("first", 3):
      for baseline in [10, 12, baselines[step], 48.5, -1, .nan] {
        events.intrinsicSize(Self.size, firstBaseline: baseline)
      }
      events.intrinsicSize(.zero, firstBaseline: 10)
    case ("first", 4): events.intrinsicSize(Self.size)
    case ("first", _): events.message("second")
    case ("second", 1): module.retired!.intrinsicSize(Self.size, firstBaseline: 5)
    case ("second", _): events.message("refused")
    default: return true
    }
    return false
  }
}
