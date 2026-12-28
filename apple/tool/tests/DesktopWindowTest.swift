import AppKit

@MainActor class ExactModule {
  let context = ExactModuleContext()
  func destroy() {}
}
@MainActor final class ExactModuleContext {
  let own = Window()
  func window(_ call: CallContext) throws -> NSWindow { own }
}
struct CallContext {}
enum ModuleCallError: Error, Equatable {
  case invalidArgument(field: String, detail: String)
  case declaredRefusal(reason: String)
}
struct LocalDesktopWindow_GetWindowBoundsArgs {}
struct LocalDesktopWindow_SetBoundsArgs {
  let x: Double, y: Double, width: Double, height: Double, animate: Bool
}
struct LocalDesktopWindow_SetAspectRatioArgs { let ratio: Double }
struct WindowBounds {
  let screenX: Double, screenY: Double, outerWidth: Double, outerHeight: Double
  let availLeft: Double, availTop: Double, availWidth: Double, availHeight: Double
  var frame: [Double] { [screenX, screenY, outerWidth, outerHeight] }
  var free: [Double] { [availLeft, availTop, availWidth, availHeight] }
}

// These names shadow the platform's, so the provider meets displays and settings of the test.
@MainActor final class NSScreen {
  class var screens: [NSScreen] { NSWorkspace.shared.screens }
  let frame: CGRect
  let visibleFrame: CGRect
  init(_ frame: CGRect, menu: CGFloat, dock: CGFloat) {
    self.frame = frame
    visibleFrame = CGRect(
      x: frame.minX, y: frame.minY + dock, width: frame.width, height: frame.height - menu - dock)
  }
}
@MainActor final class NSWorkspace {
  static let shared = NSWorkspace()
  var screens: [NSScreen] = []
  var accessibilityDisplayShouldReduceMotion = false
}

/// Never on a display. A move that would show it, or take the focus, ends the test.
final class Window: NSWindow {
  var shown = false
  var full = false
  var resizing = false
  var frames: [CGRect] = []
  var hurried = false

  convenience init() {
    self.init(
      contentRect: CGRect(x: 100, y: 200, width: 480, height: 300),
      styleMask: [.titled, .resizable], backing: .buffered, defer: true)
    isReleasedWhenClosed = false
    contentMinSize = CGSize(width: 320, height: 240)
  }

  override var isVisible: Bool { shown }
  override var inLiveResize: Bool { resizing }
  override var styleMask: StyleMask {
    get { full ? super.styleMask.union(.fullScreen) : super.styleMask }
    set { super.styleMask = newValue }
  }
  override func setFrame(_ frame: NSRect, display: Bool) {
    super.setFrame(frame, display: display)
    frames.append(frame)
    hurried = hurried || Task.isCancelled
  }
  override func order(_ place: NSWindow.OrderingMode, relativeTo other: Int) {
    fatalError("ordered the window")
  }
  override func makeKey() { fatalError("took the focus") }
  override func makeMain() { fatalError("took the focus") }
}

@MainActor struct Session {
  let module = DesktopWindowModule()
  var window: Window { module.context.own }

  func bounds() async throws -> WindowBounds {
    try await module.getWindowBounds(context: CallContext(), args: .init())
  }
  @discardableResult func set(
    _ x: Double, _ y: Double, _ width: Double, _ height: Double, animate: Bool = false
  ) async throws -> Bool {
    try await module.setBounds(
      context: CallContext(),
      args: .init(x: x, y: y, width: width, height: height, animate: animate))
  }
  func hold(_ ratio: Double) async throws -> Bool {
    try await module.setAspectRatio(context: CallContext(), args: .init(ratio: ratio))
  }
  func lands(_ asked: [Double], _ expected: [Double], line: UInt = #line) async throws {
    let moved = try await set(asked[0], asked[1], asked[2], asked[3])
    let frame = try await bounds().frame
    precondition(moved && frame == expected, "asked \(asked), found \(frame)", line: line)
  }
}

@main struct Main {
  @MainActor static func main() async throws {
    _ = NSApplication.shared
    // The second display is to the left of the primary one and 515 points higher at its top.
    NSWorkspace.shared.screens = [
      NSScreen(CGRect(x: 0, y: 0, width: 1440, height: 900), menu: 25, dock: 80),
      NSScreen(CGRect(x: -2560, y: 0, width: 2560, height: 1440), menu: 25, dock: 0),
    ]
    try await zones()
    try await reachable()
    try await moves()
    try await shapes()
    try await refusals()
  }

  static let free = [[0.0, 25, 1440, 795], [-2560.0, -515, 2560, 1415]]

  @MainActor static func zones() async throws {
    let session = Session()
    try await session.lands([100, 60, 480, 302], [100, 60, 480, 302])
    for display in free {
      let (left, top, width, height) = (display[0], display[1], display[2], display[3])
      try await session.set(left + 50, top + 50, 480, 302)
      let bounds = try await session.bounds()
      precondition(bounds.free == display, "\(bounds.free)")
      for x in [left + 12, left + width - 480 - 12] {
        for y in [top + 12, top + ((height - 302) / 2).rounded(), top + height - 302 - 12] {
          try await session.lands([x, y, 480, 302], [x, y, 480, 302])
        }
      }
    }
    // AppKit puts a window on whole points.
    try await session.lands([100.4, 60, 480, 302], [100, 60, 480, 302])
    // Across both displays, with the title bar on each.
    try await session.lands([-200, 100, 480, 302], [-200, 100, 480, 302])
  }

  @MainActor static func reachable() async throws {
    let session = Session()
    let window = session.window
    let title = window.frame.height - window.contentLayoutRect.height
    precondition(title > 0 && title < 60, "\(title)")
    // Under the menu bar, behind the Dock, and past the right edge.
    try await session.lands([100, 0, 480, 302], [100, 25, 480, 302])
    try await session.lands([100, 5000, 480, 302], [100, 820 - title, 480, 302])
    try await session.lands([1e300, 100, 480, 302], [1440 - 120, 100, 480, 302])
    // Above the primary display and right of the other one, where no display is.
    try await session.lands([100, -300, 480, 302], [100, 25, 480, 302])
    try await session.lands([-1e300, -1e300, 480, 302], [-2560 + 120 - 480, -515, 480, 302])
    // A size is between the window's own minimum and all displays together.
    let least = window.minSize
    precondition(least.width == 320 && least.height == 240 + title, "\(least)")
    try await session.lands([100, 100, 1, 1], [100, 100, 320, 240 + title])
    try await session.lands([0, 25, 1e300, 1e300], [0, 25, 4000, 1440])

    window.styleMask = [.borderless]
    window.contentMinSize = .zero
    try await session.lands([1e300, 1e300, 20, 90], [1440 - 20, 820 - 40, 20, 90])
    try await session.lands([1e300, 1e300, 300, 90], [1440 - 40, 820 - 40, 300, 90])
    try await session.lands([1e300, 1e300, 20, 20], [1440 - 20, 820 - 20, 20, 20])
  }

  @MainActor static func moves() async throws {
    let session = Session()
    let window = session.window
    func start() async throws {
      try await session.set(100, 100, 480, 302)
      window.frames = []
    }
    func steps(_ x: Double) async throws -> (Bool, Int) {
      try await start()
      let arrived = try await session.set(x, 100, 700, 402, animate: true)
      return (arrived, window.frames.count)
    }
    // An unseen window is there at once.
    var result = try await steps(600)
    precondition(result == (true, 1), "\(result)")
    window.shown = true
    result = try await steps(600)
    let widths = window.frames.map(\.width)
    precondition(result.0 && result.1 > 2 && widths == widths.sorted(), "\(widths)")
    let bounds = try await session.bounds()
    precondition(bounds.frame == [600, 100, 700, 402])
    let stays = try await session.set(600, 100, 700, 402, animate: true)
    precondition(stays && window.frame.width == 700)
    NSWorkspace.shared.accessibilityDisplayShouldReduceMotion = true
    result = try await steps(600)
    precondition(result == (true, 1), "\(result)")
    NSWorkspace.shared.accessibilityDisplayShouldReduceMotion = false

    func interrupt(_ stop: @escaping @MainActor () async throws -> Void) async throws -> Bool {
      try await start()
      let move = Task { try await session.set(600, 100, 700, 402, animate: true) }
      let deadline = ContinuousClock.now + .seconds(20)
      while window.frames.isEmpty {
        precondition(ContinuousClock.now < deadline, "the move did not start")
        try await Task.sleep(for: .milliseconds(1))
      }
      try await stop()
      return try await move.value
    }
    // A newer call wins, and the older one says that it did not arrive.
    var arrived = try await interrupt { try await session.set(20, 40, 480, 302) }
    var frame = try await session.bounds().frame
    precondition(!arrived && frame == [20, 40, 480, 302], "\(arrived) \(frame)")
    // So does the person, who drags the window or an edge of it, or closes it.
    let hands: [@MainActor () -> Void] = [
      { window.setFrame(window.frame.offsetBy(dx: 30, dy: 0), display: true) },
      { window.resizing = true }, { window.shown = false }, { session.module.destroy() },
    ]
    for (index, hand) in hands.enumerated() {
      var held = CGRect.zero
      arrived = try await interrupt {
        hand()
        held = window.frame
      }
      precondition(!arrived && window.frame == held, "\(index): \(window.frame)")
      (window.resizing, window.shown) = (false, true)
    }
    // While an edge is in the person's hand, no call changes the window.
    try await start()
    window.resizing = true
    for animate in [false, true] {
      let taken = try await session.set(600, 100, 700, 402, animate: animate)
      precondition(!taken)
    }
    let held = try await session.hold(2)
    precondition(!held && window.frames.isEmpty && window.contentAspectRatio == .zero)
    window.resizing = false

    // The page cancels a call when it leaves. Its window does not stop halfway.
    let gone = Task { try await session.set(600, 100, 700, 402, animate: true) }
    gone.cancel()
    arrived = try await gone.value
    frame = try await session.bounds().frame
    precondition(arrived && frame == [600, 100, 700, 402] && window.frames.count > 2)
    precondition(!window.hurried, "A cancelled task does not wait between its steps")
    // It also cancels one when it sends the next. The window turns back from where it is.
    try await start()
    let first = Task { try await session.set(600, 100, 700, 402, animate: true) }
    while window.frames.isEmpty { try await Task.sleep(for: .milliseconds(1)) }
    first.cancel()
    let next = try await session.set(100, 100, 480, 302, animate: true)
    arrived = try await first.value
    let widest = window.frames.map(\.width).max()!
    precondition(next && !arrived && widest < 700, "\(next) \(arrived) \(widest)")
  }

  @MainActor static func shapes() async throws {
    let session = Session()
    let window = session.window
    let title = window.frame.height - window.contentLayoutRect.height
    func held() -> Double { window.contentAspectRatio.width / window.contentAspectRatio.height }
    func hold(_ ratio: Double, _ expected: [Double], line: UInt = #line) async throws {
      let took = try await session.hold(ratio)
      let frame = try await session.bounds().frame
      precondition(took && frame == expected, "\(took) \(frame)", line: line)
      precondition(abs(held() - ratio) < 1e-9, "holds \(held())", line: line)
    }
    // The width and the top left corner stay.
    try await session.set(100, 60, 640, 600)
    try await hold(16 / 9, [100, 60, 640, 360 + title])
    // The page at this width is taller than the display.
    try await session.set(0, 25, 1200, 600)
    let most = 795 - title
    try await hold(1, [0, 25, most, 795])
    // Narrower than the window may be.
    try await session.set(0, 25, 320, 700)
    try await hold(16 / 9, [0, 25, 427, 240 + title])
    // No display is that wide, and the shape before stays.
    let refused = try await session.hold(1000)
    precondition(!refused && abs(held() - 16 / 9) < 1e-9)
    let released = try await session.hold(0)
    precondition(released && window.contentAspectRatio == .zero)
    precondition(window.contentResizeIncrements == CGSize(width: 1, height: 1))

    // A move and a shape from one press: the move goes on if it leads to the shape.
    window.shown = true
    for (width, height, arrives) in [
      (480, 270 + title, true), (480.6, 270.3 + title, true), (480, 500, false),
    ] {
      try await session.set(0, 25, 700, 500)
      window.frames = []
      let move = Task { try await session.set(300, 100, width, height, animate: true) }
      while window.frames.isEmpty { try await Task.sleep(for: .milliseconds(1)) }
      let took = try await session.hold(16 / 9)
      let arrived = try await move.value
      let frame = try await session.bounds().frame
      let near = zip(frame, [300, 100, width, 270 + title]).allSatisfy { abs($0 - $1) <= 1 }
      precondition(took && arrived == arrives && near, "\(frame)")
      precondition(!arrives || window.frames.count > 2)
    }
  }

  @MainActor static func refusals() async throws {
    let session = Session()
    let before = session.window.frame
    for (width, height, field) in [(0.0, 302.0, "width"), (480, -1, "height")] {
      do {
        try await session.set(0, 0, width, height)
        fatalError("took a size of \(width) by \(height)")
      } catch ModuleCallError.invalidArgument(let name, _) {
        precondition(name == field)
      }
    }
    do {
      _ = try await session.hold(-1)
      fatalError("took a ratio of -1")
    } catch ModuleCallError.invalidArgument {}
    session.window.full = true
    let taken = try await [session.set(0, 0, 480, 302), session.hold(2)]
    session.window.full = false
    precondition(taken == [false, false] && session.window.frame == before)
    precondition(session.window.contentAspectRatio == .zero)
    NSWorkspace.shared.screens = []
    do {
      _ = try await session.bounds()
      fatalError("found a display")
    } catch ModuleCallError.declaredRefusal {}
  }
}
