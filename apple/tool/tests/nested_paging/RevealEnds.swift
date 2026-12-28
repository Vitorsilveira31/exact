import UIKit

enum SceneFlag { static let scrolls: UInt32 = 1 }
enum SceneNativeEvent { case revealend }
struct NativeTarget { let node: UInt32 }

/// Two scroll views around a target, as the scene describes them: 1 > 2 > 3.
final class Snapshot {
  struct Node {
    var generation: UInt32 = 1
    var flags: UInt32
    var frame: CGRect
    var x: CGFloat { frame.minX }
    var y: CGFloat { frame.minY }
  }
  var nodes: [UInt32: Node] = [
    1: Node(flags: SceneFlag.scrolls, frame: CGRect(x: 0, y: 0, width: 200, height: 300)),
    2: Node(flags: SceneFlag.scrolls, frame: CGRect(x: 0, y: 600, width: 200, height: 200)),
    3: Node(flags: 0, frame: CGRect(x: 0, y: 900, width: 200, height: 40)),
    4: Node(flags: 0, frame: CGRect(x: 0, y: 0, width: 200, height: 40)),
  ]
  var order: [UInt32] { nodes.keys.sorted() }
  func node(_ id: UInt32) -> Node? { nodes[id] }
  func nativeTarget(_ id: UInt32) -> NativeTarget? { NativeTarget(node: id) }
  var dialog = false
  func inert(_ id: UInt32) -> Bool { dialog }
  var hidden: UInt32?
  func displayNone(_ id: UInt32) -> Bool { id == hidden }
  func parent(_ id: UInt32) -> Int64 { id == 4 ? 1 : nodes[id] == nil ? -1 : Int64(id) - 1 }
}

func reorderCredit(_ host: SessionView, _ id: UInt32) -> UIEdgeInsets { .zero }

final class HeldScroll: UIScrollView {
  var held = false
  /// The host moves this view itself from the next smooth reveal on.
  var drives = false
  var driven = false
  override var isTracking: Bool { held }
  override func setContentOffset(_ offset: CGPoint, animated: Bool) {
    if animated, drives { driven = true }
    super.setContentOffset(offset, animated: animated)
  }
}

@MainActor func endRevealActive(_ scroll: UIScrollView) -> Bool { (scroll as! HeldScroll).driven }

@MainActor final class SessionView: UIView {
  var snapshot: Snapshot? = Snapshot()
  var views: [UInt32: UIView] = [:]
  var session: UnsafeMutableRawPointer? { Unmanaged.passUnretained(self).toOpaque() }
  var answers: [String] = []
  var busy = false

  func nativeInput(
    _ target: NativeTarget, _ event: SceneNativeEvent, request: UInt64, value: String,
    reportError: Bool
  ) -> Bool {
    guard !busy else { return false }
    answers.append("\(request) \(value) at \(place)")
    return true
  }

  func scroll(_ id: UInt32) -> HeldScroll { views[id] as! HeldScroll }
  var place: [Int] { [1, 2].map { Int(scroll($0).contentOffset.y.rounded()) } }

  func send(_ batch: [(UInt32, UInt32)]) {
    if !followReveal(batch[...]) { revealElement(batch[...]) }
  }
}

@main final class RevealEnds: UIResponder, UIApplicationDelegate {
  func application(
    _ application: UIApplication, configurationForConnecting session: UISceneSession,
    options: UIScene.ConnectionOptions
  ) -> UISceneConfiguration {
    let configuration = UISceneConfiguration(name: nil, sessionRole: session.role)
    configuration.delegateClass = RevealScene.self
    return configuration
  }
}

final class RevealScene: UIResponder, UIWindowSceneDelegate {
  var window: UIWindow?
  private var failures: [String] = []

  func scene(
    _ scene: UIScene, willConnectTo session: UISceneSession, options: UIScene.ConnectionOptions
  ) {
    let window = UIWindow(windowScene: scene as! UIWindowScene)
    self.window = window
    window.rootViewController = UIViewController()
    window.makeKeyAndVisible()
    DispatchQueue.main.asyncAfter(deadline: .now() + 0.5) {
      self.check(window.rootViewController!.view)
      let report = try! JSONSerialization.data(withJSONObject: ["failures": self.failures])
      let documents = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
      try! report.write(to: documents.appendingPathComponent("reveals.json"), options: .atomic)
    }
  }

  private func check(_ page: UIView) {
    let host = SessionView(frame: CGRect(x: 0, y: 0, width: 200, height: 300))
    page.addSubview(host)
    let (outer, inner) = (HeldScroll(frame: host.bounds), HeldScroll())
    inner.frame = CGRect(x: 0, y: 600, width: 200, height: 200)
    for (id, scroll) in [(UInt32(1), outer), (2, inner)] {
      scroll.contentInsetAdjustmentBehavior = .never
      scroll.contentSize = CGSize(width: 200, height: 1200)
      host.views[id] = scroll
    }
    host.addSubview(outer)
    outer.addSubview(inner)

    func reset() {
      for scroll in [outer, inner] {
        scroll.held = false
        scroll.setContentOffset(.zero, animated: false)
      }
      host.answers = []
    }
    /// Let UIKit run until the condition holds, for two seconds at most.
    func run(_ seconds: TimeInterval = 2, until done: () -> Bool = { false }) {
      let end = Date(timeIntervalSinceNow: seconds)
      while !done(), Date() < end {
        RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.01))
      }
    }
    func expect(_ answers: [String], _ what: String) {
      run { host.answers.count >= answers.count }
      // Nothing more may follow.
      run(0.4)
      if host.answers != answers {
        failures.append("\(what): \(host.answers), expected \(answers)")
      }
    }
    func require(_ holds: Bool, _ what: String) {
      if !holds { failures.append("\(what): \(host.answers) at \(host.place)") }
    }
    let (instant, smooth): (UInt32, UInt32) = (16 + 12, 32 + 12)

    // The target stands 900 points into the inner view, which stands 600 into the outer one.
    host.send([(100, 1), (instant, 3)])
    require(host.answers.isEmpty, "an answer inside the batch")
    expect(["1 arrived at [600, 900]"], "an instant reveal")
    host.send([(100, 2), (smooth, 3)])
    expect(["1 arrived at [600, 900]", "2 unchanged at [600, 900]"], "a target in place")

    reset()
    host.send([(100, 3), (smooth, 3)])
    require(host.place == [0, 0], "a smooth reveal that jumped")
    expect(["3 arrived at [600, 900]"], "a smooth reveal of both views")

    reset()
    host.send([(100, 4), (smooth, 3)])
    run { inner.contentOffset.y > 100 }
    inner.held = true
    run { !host.answers.isEmpty }
    require(
      host.answers.count == 1 && host.answers[0].hasPrefix("4 interrupted"),
      "a finger on the inner view")

    reset()
    host.send([(100, 5), (smooth, 3)])
    run { inner.contentOffset.y > 100 }
    inner.setContentOffset(inner.contentOffset, animated: false)
    run { !host.answers.isEmpty }
    require(
      host.answers.count == 1 && host.answers[0].hasPrefix("5 interrupted"),
      "another scroll stopped the inner view")

    reset()
    host.send([(100, 6), (smooth, 3)])
    run { outer.contentOffset.y > 100 }
    // The second reveal shares the outer view only.
    host.send([(100, 7), (smooth, 4)])
    run { host.answers.count == 2 }
    require(
      host.answers.count == 2 && host.answers[0].hasPrefix("6 superseded")
        && host.answers[1].hasPrefix("7 arrived at [0,"),
      "a second reveal")

    reset()
    host.send([(100, 8), (smooth, 3)])
    run { inner.contentOffset.y > 100 }
    host.snapshot?.nodes[3]?.generation = 2
    run { !host.answers.isEmpty }
    require(
      host.answers.count == 1 && host.answers[0].hasPrefix("8 removed"),
      "a target that went away")

    // The host stays with a target whose place can still change, also one less than a point away.
    for (ticket, start) in [(UInt32(16), CGPoint.zero), (17, CGPoint(x: 600, y: 899.5))] {
      reset()
      outer.contentOffset.y = start.x
      inner.contentOffset.y = start.y
      inner.drives = true
      host.send([(100, ticket), (smooth, 3)])
      run { inner.contentOffset.y > 899.6 }
      // A resting finger only holds the host's motion.
      inner.held = true
      run(0.5)
      inner.held = false
      run(0.5)
      require(
        host.answers.isEmpty && host.place == [600, 900], "an answer before the host was done")
      (inner.drives, inner.driven) = (false, false)
      expect(["\(ticket) arrived at [600, 900]"], "a motion of the host's own")
    }

    // The motion under way leads to another target.
    reset()
    outer.contentOffset.y = 600
    inner.contentOffset.y = 900
    inner.driven = true
    host.send([(100, 18), (smooth, 3)])
    expect(["18 unchanged at [600, 900]"], "a target in place during another motion")
    inner.driven = false

    // Node 2 is the inner view itself, and node 3 the target.
    for hidden in [UInt32(2), 3] {
      reset()
      host.send([(100, 15), (smooth, 3)])
      run { inner.contentOffset.y > 100 }
      host.snapshot?.hidden = hidden
      run { !host.answers.isEmpty }
      require(
        host.answers.count == 1 && host.answers[0].hasPrefix("15 removed"),
        "a target that lost its box")
      host.snapshot?.hidden = nil
    }

    reset()
    host.send([(100, 10), (smooth, 3)])
    run { inner.contentOffset.y > 100 }
    // The dialog does not stop a reveal, and what is behind it takes nothing over.
    host.snapshot?.dialog = true
    host.send([(100, 11), (smooth, 4)])
    run { host.answers.count == 2 }
    require(
      host.answers.count == 2 && host.answers[0].hasPrefix("11 removed")
        && host.answers[1] == "10 arrived at [600, 900]",
      "a dialog over a reveal under way")
    host.snapshot?.dialog = false

    reset()
    host.views[2] = nil
    host.send([(100, 12), (instant, 3)])
    host.views[2] = inner
    expect(["12 removed at [0, 0]"], "a scroll view without a view of its own")

    for hidden in [UInt32(2), 3] {
      reset()
      host.snapshot?.hidden = hidden
      host.send([(100, 14), (instant, 3)])
      expect(["14 removed at [0, 0]"], "a target without a box")
    }
    host.snapshot?.hidden = nil

    reset()
    host.busy = true
    host.send([(101, 9)])
    run(0.2)
    host.busy = false
    expect(["9 removed at [0, 0]"], "a target that never was, once the host can answer")

    // The page overflows only sideways. Its insets must not move it vertically.
    reset()
    outer.contentSize = CGSize(width: 240, height: 300)
    outer.contentInset = UIEdgeInsets(top: 62, left: 0, bottom: 34, right: 0)
    outer.contentOffset = .zero
    inner.frame = CGRect(x: 40, y: 0, width: 200, height: 300)
    host.snapshot?.nodes[2]?.frame = inner.frame
    let startBoth: UInt32 = 16
    host.revealElement([(startBoth, 3)])
    require(
      outer.contentOffset == CGPoint(x: 40, y: 0) && inner.contentOffset.y == 900,
      "the page should scroll only sideways")

    // The last row cannot reach the top. Keep both axes where the reader left them.
    outer.contentSize = outer.bounds.size
    outer.contentInset = UIEdgeInsets(top: 0, left: 20, bottom: 34, right: 0)
    let reading = CGPoint(x: -8, y: 0)
    outer.contentOffset = reading
    inner.frame.origin.x = 0
    host.snapshot?.nodes[2]?.frame = inner.frame
    host.snapshot?.nodes[3]?.frame.origin.y = 1160
    var destination: CGPoint?
    host.revealElement([(startBoth, 3)]) { if $0 == 1 { destination = $1 } }
    require(destination == reading, "the reveal predicted a move on a page that fits")
    host.revealElement([(startBoth, 3)])
    require(
      outer.contentOffset == reading && inner.contentOffset.y == 900,
      "the page exposed its left or bottom inset")

    // A direct reveal can use the top inset only if the reader can scroll the page.
    outer.contentInset.top = 62
    for (scrolling, interaction, y) in [
      (false, true, CGFloat(0)), (true, false, 0), (true, true, -62),
    ] {
      outer.isScrollEnabled = scrolling
      outer.isUserInteractionEnabled = interaction
      outer.contentOffset = .zero
      host.revealElement([(instant, 4)])
      require(
        outer.contentOffset.y == y,
        "direct reveal with scrolling \(scrolling), interaction \(interaction)")
    }
  }
}
