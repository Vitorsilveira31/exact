import UIKit

private final class Page: UIScrollView {
  var animatedTarget: CGPoint?
  override func setContentOffset(_ offset: CGPoint, animated: Bool) {
    animatedTarget = offset
  }
}

@main struct GrowingEnd {
  @MainActor static func main() {
    UserDefaults.standard.removeObject(forKey: "still")
    let host = SessionView()
    let window = UIWindow(frame: CGRect(x: 0, y: 0, width: 200, height: 300))
    let scroll = Transcript(frame: window.bounds)
    window.addSubview(scroll)
    scroll.contentInsetAdjustmentBehavior = .never
    scroll.contentInset.bottom = 10
    scroll.tag = 1
    scroll.delegate = host
    host.views[1] = scroll
    func grow(_ height: CGFloat) {
      scroll.contentSize = CGSize(width: 200, height: height)
      host.snapshot?.height = height
      host.revealElement([(46, 2)])
    }
    func frame() {
      let before = scroll.contentOffset.y
      scroll.advanceEndReveal(by: 1.0 / 60)
      host.flushReports()
      let step = scroll.contentOffset.y - before
      precondition((0...8.001).contains(step), "jumped by \(step)")
    }
    grow(280)
    checkResize()
    for line in 1...100 {
      grow(280 + CGFloat(line) * 20)
      for _ in 0..<3 { frame() }
      let lag = scroll.contentSize.height - 290 - scroll.contentOffset.y
      precondition((0...40).contains(lag), "fell behind by \(lag)")
    }
    for _ in 0..<30 { frame() }
    precondition(scroll.contentOffset.y == 1990 && host.ends == [1990], "completed at \(host.ends)")

    precondition(host.savedY == [1990], "window change kept the pre-reveal position")
    scroll.holding = true
    grow(2300)
    frame()
    precondition(scroll.contentOffset.y == 1990)
    scroll.holding = false
    frame()
    precondition(scroll.contentOffset.y > 1990)
    scroll.panning = true
    scroll.delegate?.scrollViewWillBeginDragging?(scroll)
    precondition(!endRevealActive(scroll), "drag left the reveal active")
    scroll.contentOffset.y = 1800
    scroll.animatedTarget = nil
    grow(2320)
    precondition(scroll.animatedTarget == nil, "a smooth reveal ran against the finger")
    frame()
    let page = Page(frame: CGRect(x: 0, y: 0, width: 200, height: 600))
    page.contentInsetAdjustmentBehavior = .never
    page.contentSize = CGSize(width: 200, height: 2000)
    window.addSubview(page)
    host.views[3] = page
    host.snapshot?.paged = true
    host.revealElement([(46, 2)])
    precondition(page.animatedTarget == nil, "the drag of the list moved its page")
    host.snapshot?.paged = false
    page.removeFromSuperview()
    host.revealElement([(45, 2)])
    precondition(scroll.animatedTarget != nil, "the drag lost a reveal of another place")
    scroll.setContentOffset(CGPoint(x: 0, y: 1800), animated: false)
    scroll.panning = false
    scroll.coasting = true
    grow(2340)
    frame()
    scroll.coasting = false
    frame()
    precondition(scroll.contentOffset.y == 1800, "growth pulled the reader back")

    scroll.coasting = true
    scroll.panning = true
    scroll.animatedTarget = nil
    host.revealElement([(46, 2)])
    precondition(scroll.animatedTarget?.y == 2050, "lost a jump during deceleration")
    scroll.panning = false
    scroll.coasting = false
    scroll.setContentOffset(CGPoint(x: 0, y: 2050), animated: false)
    scroll.panning = true
    grow(2360)
    frame()
    scroll.panning = false
    scroll.coasting = true
    grow(2380)
    frame()
    precondition(scroll.contentOffset.y == 2050)
    scroll.coasting = false
    for _ in 0..<30 { frame() }
    precondition(scroll.contentOffset.y == 2090, "lost growth during a clamped gesture")

    grow(2400)
    frame()
    host.revealElement([(30, 2)])
    precondition(scroll.contentOffset.y == 2110)
    grow(2420)
    host.revealElement([(54, 1), (55, 0), (56, Float(-30).bitPattern)])
    frame()
    precondition(scroll.contentOffset.y == 2080, "the reveal outlived scrollBy")
    scroll.contentOffset.y = 2130
    scroll.coasting = true
    grow(2440)
    frame()
    scroll.contentOffset.y = 2090
    scroll.coasting = false
    frame()
    precondition(scroll.contentOffset.y == 2090, "the reader left the edge at release")
    scroll.contentOffset.y = 2150
    grow(2460)
    frame()
    precondition(!scroll.canRestoreReader, "insets can overwrite the moving reader")
    let interrupted = scroll.contentOffset
    precondition(scroll.delegate?.scrollViewShouldScrollToTop?(scroll) == true)
    frame()
    precondition(scroll.contentOffset == interrupted && !endRevealActive(scroll))
    precondition(scroll.canRestoreReader)
    scroll.contentOffset.y = 2170
    grow(2480)
    frame()
    scroll.contentOffset.y = 2000
    scroll.advanceEndReveal(by: 1.0 / 60)
    precondition(scroll.contentOffset.y == 2000 && !endRevealActive(scroll), "direct write lost")

    for offset: CGFloat in [2240, 2000] {
      scroll.contentSize.height = 2480
      scroll.setContentOffset(CGPoint(x: 0, y: 2190), animated: false)
      scroll.animatedTarget = nil
      scroll.coasting = true
      grow(2500)
      precondition(endRevealActive(scroll))
      scroll.contentOffset.y = offset
      host.revealElement([(46, 2)])
      precondition(
        scroll.animatedTarget?.y == 2210 && !endRevealActive(scroll),
        "lost UIKit destination while coasting at \(offset)")
      scroll.coasting = false
    }

    scroll.setContentOffset(CGPoint(x: 0, y: 2210), animated: false)
    scroll.coasting = true
    grow(2520)
    scroll.contentOffset.y = 2240
    let saved = host.savedY
    scroll.coasting = false
    frame()
    precondition(!endRevealActive(scroll) && host.savedY == saved, "completed beyond the end")
    scroll.setContentOffset(CGPoint(x: 0, y: 2230), animated: false)
    grow(2540)
    precondition(endRevealActive(scroll))
    scroll.isHidden = true
    precondition(!endRevealActive(scroll), "hidden scroll kept the display link")
    print("growing end passed")
  }

  @MainActor private static func checkResize() {
    let window = UIWindow(frame: CGRect(x: 0, y: 0, width: 200, height: 300))
    let host = SessionView()
    let scroll = Transcript(frame: window.bounds)
    window.addSubview(scroll)
    scroll.contentInsetAdjustmentBehavior = .never
    scroll.contentSize = CGSize(width: 200, height: 900)
    scroll.contentOffset.y = 600
    scroll.tag = 1
    host.views[1] = scroll
    host.snapshot?.height = 900
    let clock = FoldClock(window.layer)
    defer { clock.resume() }

    func resize(_ height: CGFloat, width: CGFloat = 200, top: CGFloat = 0) {
      scroll.frame = CGRect(x: 0, y: top, width: width, height: height)
      host.revealElement([(18, 2)])
      precondition(scroll.contentOffset.y == 900 - height, "the model must reach the end at once")
    }

    func travel(from start: CGFloat, to end: CGFloat) {
      var previous = start
      for _ in 0..<18 {
        clock.step()
        let shown = scroll.layer.presentation()!.bounds.origin.y
        precondition(abs(shown - previous) < 12, "jumped from \(previous) to \(shown)")
        precondition((shown - previous) * (end - start) >= 0, "reversed direction")
        previous = shown
      }
      precondition(abs(previous - end) < 0.5, "missed the new end")
    }

    resize(222)
    travel(from: 600, to: 678)
    resize(300)
    travel(from: 678, to: 600)

    // Delete a line and type it again before the first resize finishes.
    discardRevealTravel(scroll)
    for height: CGFloat in [320, 300] {
      UIViewPropertyAnimator(duration: 0.25, curve: .easeOut) {
        scroll.frame.size.height = height
      }.startAnimation()
      CATransaction.flush()
      host.revealElement([(18, 2)])
      for _ in 0..<4 {
        clock.step()
        let end = scroll.layer.presentation()!.bounds.maxY
        precondition(
          abs(end - 900) < 1, "resize separated the last row from the edge by \(end - 900)")
      }
    }
    for _ in 0..<18 { clock.step() }

    // Two changes can reach UIKit before either animation has a start time.
    for height: CGFloat in [320, 290] {
      UIViewPropertyAnimator(duration: 0.25, curve: .easeOut) {
        scroll.frame.size.height = height
      }.startAnimation()
    }
    host.revealElement([(18, 2)])
    let pending = scroll.layer.animation(forKey: revealTravel) as? CABasicAnimation
    precondition((pending?.fromValue as? CGPoint)?.y == -30, "missed the newer pending resize")
    for _ in 0..<18 { clock.step() }
    resize(300)
    travel(from: 610, to: 600)

    func checkStill(_ reason: String) {
      clock.step()
      precondition(
        scroll.layer.presentation()!.bounds.origin.y == scroll.contentOffset.y, reason)
    }

    resize(222, width: 210)
    checkStill("eased a width change")
    resize(300)
    checkStill("eased a width change")
    resize(222, top: 78)
    checkStill("eased a moving top edge")
    resize(300)
    checkStill("eased the return of the top edge")
    scroll.holding = true
    resize(222)
    checkStill("eased under a finger")
    scroll.holding = false
    UserDefaults.standard.set(true, forKey: "still")
    resize(300)
    checkStill("ignored Reduce Motion")
    UserDefaults.standard.removeObject(forKey: "still")

    for recycle in [true, false] {
      func reset() {
        if recycle { host.resetRecycledScroll(1, scroll) } else { discardRevealTravel(scroll) }
      }
      scroll.frame.size.height = 222
      reset()
      scroll.contentOffset.y = 600
      host.revealElement([(18, 2)])
      checkStill("kept a pending resize")
      resize(300)
      reset()
      checkStill("kept a running resize")
      scroll.contentOffset.y = 600
    }

    resize(222)
    clock.step()
    let touched = scroll.layer.presentation()!.bounds.origin.y
    host.scrollViewWillBeginDragging(scroll)
    precondition(abs(scroll.contentOffset.y - touched) < 0.5, "drag lost the displayed offset")
    scroll.contentOffset.y = 600
    scroll.frame.size.height = 300
    scroll.coasting = true
    resize(222)
    checkStill("eased during a fling")
    scroll.coasting = false

    // Send empties the field before the new row arrives.
    resize(300)
    clock.step()
    let drawn = scroll.layer.presentation()!.bounds.origin.y
    precondition(drawn > 666, "dropped the thread on send")
    scroll.contentSize.height += 100
    host.snapshot?.height = 1000
    host.revealElement([(46, 2)])
    precondition(endRevealActive(scroll) && scroll.animatedTarget == nil, "UIKit took over Send")
    precondition(abs(scroll.contentOffset.y - drawn) < 0.5, "lost the displayed offset")
    scroll.advanceEndReveal(by: 1.0 / 60)
    precondition(scroll.contentOffset.y > drawn + 1, "the new row did not move up")
    scroll.cancelEndReveal()
    UserDefaults.standard.set(true, forKey: "still")
    scroll.contentSize.height += 20
    host.snapshot?.height = 1020
    host.revealElement([(46, 2)])
    precondition(scroll.contentOffset.y == 720 && !endRevealActive(scroll))
    UserDefaults.standard.removeObject(forKey: "still")
  }
}
