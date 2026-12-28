// Calls its targets as UIKit does, after the finger has moved.
private final class Finger: UIPanGestureRecognizer {
  private var targets: [(target: AnyObject, action: Selector)] = []
  private var phase = UIGestureRecognizer.State.possible
  override var state: UIGestureRecognizer.State {
    get { phase }
    set { phase = newValue }
  }
  weak var scroll: UIView?
  override var view: UIView? { scroll }
  override func addTarget(_ target: Any, action: Selector) {
    targets.append((target as AnyObject, action))
  }
  override func removeTarget(_ target: Any?, action: Selector?) {
    targets.removeAll { $0.target === target as AnyObject && $0.action == action }
  }
  func report(_ state: UIGestureRecognizer.State) {
    phase = state
    for (target, action) in targets { _ = target.perform(action, with: self) }
  }
}

private final class DraggedList: UIScrollView {
  let finger = Finger()
  override var panGestureRecognizer: UIPanGestureRecognizer { finger }
}

// A sheet as UIKit presents it, with a resting place of its own.
private final class Sheet: UIViewController {
  var slide: Slide?
  override var transitionCoordinator: UIViewControllerTransitionCoordinator? { slide }
  static let rest = CGRect(x: 0, y: 62, width: 390, height: 782)
  private final class Presentation: UIPresentationController {
    override var presentedView: UIView? { presentedViewController.view }
    override var frameOfPresentedViewInContainerView: CGRect { Sheet.rest }
  }
  private lazy var presentation = Presentation(presentedViewController: self, presenting: nil)
  override var presentationController: UIPresentationController? { presentation }
  private final class Presenter: UIViewController {
    weak var sheet: UIViewController?
    override var presentedViewController: UIViewController? { sheet }
  }
  private let presenter = Presenter()
  override var presentingViewController: UIViewController? {
    presenter.sheet = self
    return presenter
  }
}

private final class Slide: NSObject, UIViewControllerTransitionCoordinator {
  typealias Callback = (UIViewControllerTransitionCoordinatorContext) -> Void
  var release: Callback?
  var finish: Callback?
  var ticks = 0
  @objc func frame() { ticks += 1 }

  var isCancelled = false
  var isInteractive: Bool { !isCancelled }
  let isAnimated = true
  let initiallyInteractive = true
  let isInterruptible = true
  let presentationStyle = UIModalPresentationStyle.pageSheet
  let transitionDuration = 0.3
  let percentComplete: CGFloat = 0.2
  let completionVelocity: CGFloat = 0
  let completionCurve = UIView.AnimationCurve.easeOut
  let containerView = UIView()
  let targetTransform = CGAffineTransform.identity
  func viewController(forKey key: UITransitionContextViewControllerKey) -> UIViewController? { nil }
  func view(forKey key: UITransitionContextViewKey) -> UIView? { nil }
  func animate(alongsideTransition animation: Callback?, completion: Callback?) -> Bool {
    finish = completion
    return true
  }
  func animateAlongsideTransition(
    in view: UIView?, animation: Callback?, completion: Callback?
  ) -> Bool { false }
  func notifyWhenInteractionEnds(_ handler: @escaping Callback) {}
  func notifyWhenInteractionChanges(_ handler: @escaping Callback) { release = handler }
}

extension KeyboardResizeMain {
  static func checkDrag(_ root: FakeRootView, _ page: SessionView, _ shown: CGRect) {
    let list = DraggedList()
    list.translatesAutoresizingMaskIntoConstraints = false
    list.contentInsetAdjustmentBehavior = .never
    list.contentSize.height = 200
    list.finger.scroll = list
    page.addSubview(list)
    NSLayoutConstraint.activate([
      list.topAnchor.constraint(equalTo: page.topAnchor),
      list.bottomAnchor.constraint(equalTo: page.bottomAnchor),
      list.widthAnchor.constraint(equalTo: page.widthAnchor),
    ])
    let prior = root.fakeKeyboard.overrideFrame
    defer {
      root.fakeKeyboard.overrideFrame = prior
      list.removeFromSuperview()
      postKeyboard(UIResponder.keyboardWillHideNotification, screenRect: nil)
    }
    func hold(_ top: CGFloat, _ state: UIGestureRecognizer.State = .changed) {
      root.fakeKeyboard.overrideFrame = CGRect(
        x: 0, y: top, width: root.bounds.width, height: root.bounds.maxY - top)
      list.finger.report(state)
    }
    func ends(_ y: CGFloat) -> Bool {
      page.lastResize.maxY == y
        && FoldHost.sampleKeyboardHeight(of: page) == Float(root.bounds.maxY - y)
        && KeyboardHost.keyboardGuide(in: root)?.1.minY == (y < root.bounds.maxY ? y : 0)
    }
    func open() {
      root.fakeKeyboard.overrideFrame = shown
      postKeyboard(UIResponder.keyboardWillChangeFrameNotification, screenRect: shown)
      check(ends(shown.minY), "the page opened away from the keyboard")
    }
    func mode(_ next: UIScrollView.KeyboardDismissMode) {
      list.keyboardDismissMode = next
      followKeyboardDrag(list)
    }

    open()
    for (next, top): (UIScrollView.KeyboardDismissMode, CGFloat) in [
      (.interactive, 620), (.interactiveWithAccessory, 700),
    ] {
      mode(next)
      hold(top)
      check(ends(top), "the page stayed behind the finger")
    }
    let sheet = GuideSheet(frame: root.bounds)
    root.addSubview(sheet)
    let (layouts, publications) = (page.resizeCount, page.publications)
    for (top, moves) in [(CGFloat(700), 0), (620, 1)] {
      hold(top)
      check(
        page.resizeCount == layouts + moves && page.publications == publications + moves
          && sheet.reports.count == moves,
        "a resting finger caused work, or one move caused it twice")
    }
    sheet.removeFromSuperview()
    list.contentOffset.y = -50
    hold(660)
    check(list.contentOffset.y == -50, "the list left the finger as it grew")
    hold(300)
    check(ends(shown.minY), "the page rose above the docked keyboard")
    hold(700)

    // UIKit moves the guide to its rest before it reports the motion there.
    hold(root.bounds.maxY - root.safeAreaInsets.bottom, .ended)
    check(ends(700), "the page left the finger without the keyboard's motion")
    page.animatedHeights.removeAll()
    postKeyboard(
      UIResponder.keyboardWillShowNotification, screenRect: shown, duration: 0.25, curve: 7)
    check(
      ends(shown.minY) && page.animatedHeights == [shown.minY],
      "the page jumped back with the returning keyboard")
    check(list.contentOffset.y == -50, "the list left its bounce when the finger lifted")
    postKeyboard(
      UIResponder.keyboardWillHideNotification, screenRect: nil, duration: 0.25, curve: 7)
    check(list.contentOffset.y == 0, "a drag that had ended still held the list")

    open()
    hold(620)
    list.contentSize.height = 1000
    list.contentOffset.y = 380
    postKeyboard(
      UIResponder.keyboardWillHideNotification, screenRect: nil, duration: 0.25, curve: 7)
    check(
      list.contentOffset.y == 1000 - root.bounds.maxY, "the list stayed past its end as it grew")
    list.contentOffset.y = 0
    open()

    // A drag can catch the keyboard while it still opens.
    let clock = root.window!.layer
    postKeyboard(UIResponder.keyboardWillHideNotification, screenRect: nil)
    CATransaction.flush()
    clock.timeOffset = clock.convertTime(CACurrentMediaTime(), from: nil)
    clock.speed = 0
    root.fakeKeyboard.overrideFrame = shown
    postKeyboard(
      UIResponder.keyboardWillChangeFrameNotification, screenRect: shown, duration: 1, curve: 7)
    hold(620)
    CATransaction.flush()
    let height = page.layer.presentation()?.bounds.height
    clock.speed = 1
    clock.timeOffset = 0
    check(height == 620, "the opening motion went on under the finger")

    page.animatedHeights.removeAll()
    postKeyboard(
      UIResponder.keyboardWillHideNotification, screenRect: nil, duration: 0.25, curve: 7)
    check(
      ends(root.bounds.maxY) && page.animatedHeights == [root.bounds.maxY],
      "the page jumped away with the leaving keyboard")
    hold(700)
    check(ends(root.bounds.maxY), "a scroll without a keyboard moved the page")

    // A floating keyboard covers the page without taking room.
    let floating = CGRect(x: 60, y: 400, width: 270, height: 200)
    root.fakeKeyboard.overrideFrame = floating
    postKeyboard(UIResponder.keyboardWillChangeFrameNotification, screenRect: floating)
    root.fakeKeyboard.overrideFrame = floating.offsetBy(dx: 0, dy: 30)
    list.finger.report(.changed)
    check(page.lastResize == root.bounds, "a scroll under a floating keyboard moved the page")

    // Undocking narrows the guide before UIKit reports a frame.
    open()
    root.fakeKeyboard.overrideFrame = CGRect(x: 60, y: 620, width: 270, height: 200)
    list.finger.report(.changed)
    check(ends(shown.minY), "a scroll moved the page to an undocking keyboard")

    for next: UIScrollView.KeyboardDismissMode in [.onDrag, .none] {
      open()
      mode(.interactive)
      mode(next)
      hold(700)
      check(ends(shown.minY), "a list without interactive dismissal followed the guide")
    }

    // A drag from the top of a list takes the sheet along, or resizes it between detents.
    open()
    mode(.interactive)
    let card = Sheet()
    card.view.frame = Sheet.rest.offsetBy(dx: 0, dy: 100)
    root.addSubview(card.view)
    card.view.addSubview(list)
    let initial = page.publications
    hold(shown.minY)
    check(page.publications == initial + 1, "a sliding sheet missed a stationary keyboard")
    hold(700)
    check(ends(shown.minY), "the page moved in a sheet that slides as a whole")
    card.view.frame.size.height -= 100
    hold(700)
    check(ends(700), "the page stayed behind the finger in a sheet that changes its height")
    // The list moved the guide first. Now the same finger takes the whole sheet.
    let slide = Slide()
    card.slide = slide
    card.view.frame = Sheet.rest.offsetBy(dx: 0, dy: 100)
    hold(shown.minY)
    CATransaction.flush()
    slide.isCancelled = true
    slide.release?(slide)
    let before = page.publications
    card.view.frame = Sheet.rest
    let motion = CABasicAnimation(keyPath: "position.y")
    motion.fromValue = Sheet.rest.midY + 100
    motion.toValue = Sheet.rest.midY
    motion.duration = 1
    motion.speed = 0
    motion.timeOffset = 0.5
    card.view.layer.add(motion, forKey: "return")
    CATransaction.flush()
    let deadline = Date().addingTimeInterval(2)
    func atMidpoint() -> Bool {
      guard let shown = card.view.layer.presentation() else { return false }
      return abs(shown.frame.minY - Sheet.rest.minY - 50) < 1
    }
    while (page.publications == before || !atMidpoint()) && Date() < deadline {
      RunLoop.main.run(mode: .default, before: deadline)
    }
    check(page.publications > before, "a cancelled slide missed the return")
    let rest = Sheet.rest.maxY - shown.minY
    func depth() -> CGFloat { sheetKeyboardDepth(page, card.view.bounds, in: card.view) }
    check(atMidpoint(), "the test sheet never presented the middle of its slide")
    check(abs(depth() - rest - 50) < 1, "the sheet jumped to rest during cancellation")
    card.view.layer.removeAnimation(forKey: "return")
    card.slide = nil
    slide.finish?(slide)
    check(abs(depth() - rest) < 1, "the sheet kept its moving inset")
    // A transition can lose its window without a completion.
    let detached = Slide()
    card.slide = detached
    card.view.frame = Sheet.rest.offsetBy(dx: 0, dy: 100)
    hold(shown.minY)
    detached.isCancelled = true
    detached.release?(detached)
    card.view.removeFromSuperview()
    let count = page.publications
    let sampler = CADisplayLink(target: detached, selector: #selector(Slide.frame))
    sampler.add(to: .main, forMode: .common)
    let end = Date().addingTimeInterval(2)
    while detached.ticks < 2 && Date() < end {
      RunLoop.main.run(mode: .default, before: end)
    }
    sampler.invalidate()
    check(detached.ticks >= 2 && count == page.publications, "a detached sheet kept resizing")
  }
}
