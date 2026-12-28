/// Counts the bars that UIKit lays out in the window.
private final class CountingWindow: UIWindow {
  var bars = 0
  override func didAddSubview(_ view: UIView) {
    super.didAddSubview(view)
    if view is UINavigationBar { bars += 1 }
  }
}

/// Stays in a transition for as long as the probe wants.
private final class HeldStack: UINavigationController {
  var held: UIViewControllerTransitionCoordinator?
  override var transitionCoordinator: UIViewControllerTransitionCoordinator? { held }
  func hold() { held = super.transitionCoordinator }
}

@main
@MainActor
enum FirstBarProbe {
  static func check(_ ok: Bool, _ message: String) {
    if !ok {
      fputs("FAIL: \(message)\n", stderr)
      exit(2)
    }
  }

  static func main() {
    guard #available(iOS 26.0, *) else {
      print("FIRST_BAR_SKIPPED")
      return
    }
    let window = CountingWindow(frame: UIScreen.main.bounds)
    let nav = HeldStack(rootViewController: UIViewController())
    nav.isNavigationBarHidden = true
    window.rootViewController = nav
    window.isHidden = false
    let session = SessionView(frame: window.bounds)
    nav.view.addSubview(session)
    session.navigation[10] = nav
    session.controllers[1] = nav.topViewController
    window.layoutIfNeeded()

    /// Runs the request, which fires after half a second, and a timer behind it.
    func wait(_ mode: RunLoop.Mode = .default) {
      var ended = false
      let timer = Timer(timeInterval: 0.6, repeats: false) { _ in ended = true }
      RunLoop.main.add(timer, forMode: mode)
      let deadline = Date().addingTimeInterval(10)
      while !ended, deadline.timeIntervalSinceNow > 0 {
        RunLoop.main.run(mode: mode, before: deadline)
      }
      check(ended, "the request did not end")
    }

    prepareFirstBar(session)
    check(window.bars == 0, "the bar held the first frame")
    wait(.tracking)
    check(window.bars == 0, "the bar was laid out during a scroll")
    wait()
    check(window.bars == 1, "no bar was laid out in the window")
    check(!window.subviews.contains { $0 is UINavigationBar }, "the bar stayed in the window")

    nav.pushViewController(UIViewController(), animated: true)
    nav.hold()
    check(nav.held != nil, "the push has no transition")
    prepareFirstBar(session)
    wait()
    check(window.bars == 1, "the bar was laid out during a transition")
    nav.held = nil
    wait()
    check(window.bars == 2, "the end of a transition brought no bar")

    // A sheet or another column has a stack that `navigation` does not list.
    let shown = UINavigationController(rootViewController: UIViewController())
    session.controllers[2] = shown.topViewController
    prepareFirstBar(session)
    wait()
    check(window.bars == 2, "a shown bar did not end the request")

    session.controllers = [:]
    prepareFirstBar(session)
    wait()
    check(window.bars == 2, "a closed session laid out a bar")

    weak var released: SessionView?
    autoreleasepool {
      let closed = SessionView(frame: .zero)
      released = closed
      prepareFirstBar(closed)
    }
    check(released == nil, "the request kept its session")
    window.isHidden = true
    print("FIRST_BAR_PASSED")
  }
}
