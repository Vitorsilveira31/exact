import UIKit

let sendsPressPointer = true
let sendsPressCaps = true
typealias ExactSceneTarget = ExactSceneNode

extension SessionView {
  var modals: (order: [Int], navigation: [Int: Int]) { ([1], [1: 1]) }
  var entryByNode: [UInt32: (modal_group: Int, visit: Int)] { [1: (1, 1)] }
  var controllers: [Int: UIViewController] { [1: window!.rootViewController!] }
  func presentedAlone(_: Int) -> Bool { true }
  func settledTop(_: Int) -> UIViewController? { controllers[1] }

  func controlPress(_: UIControl, value: String) { heard.append(value) }
  func postNativeInput(_: NativeTarget, _: Input, value: String) -> Bool { fatalError() }
  func runPosted(shown: Bool, activation: Bool) { fatalError() }
}

private final class Contact: UITouch {
  let button = UIControl()
  var device = UITouch.TouchType.direct
  override var type: UITouch.TouchType { device }
  override var phase: UITouch.Phase { .ended }
  override var view: UIView? { button }
  override func location(in view: UIView?) -> CGPoint { .zero }
}
private final class Sample: UIEvent {
  let contact = Contact()
  override var modifierFlags: UIKeyModifierFlags { [.alphaShift, .numericPad] }
  override func touches(for view: UIView) -> Set<UITouch>? { [contact] }
}

extension Repeat {
  static func checkEventFacts(_ window: KeyWindow, _ host: SessionView) {
    let sample = Sample()
    for (device, mask) in [(UITouch.TouchType.pencil, 96), (.indirectPointer, 64), (.direct, 80)] {
      sample.contact.device = device
      host.press(sample.contact.button, forEvent: sample)
      check(
        host.heard.last?.components(separatedBy: ",")[2] == String(mask),
        "press mask: \(host.heard)")
    }

    let page = window.rootViewController!.view!
    window.addSubview(page)
    page.tag = 1
    page.addSubview(host)
    let button = UIButton()
    button.tag = 2
    host.views[2] = button
    host.addSubview(button)
    let listener = window.keyListener(button, in: host, scene: host.snapshot!)
    check(listener?.0 == 1 && listener?.1 == 2, "modal key target: \(String(describing: listener))")

    let key = Key()
    for focus: UInt32 in [2, 3] {
      host.receiveKey(key, 1, host.snapshot!, focus: focus, composing: false)
      check(host.heard.last?.hasPrefix(" @\(focus) ") == true, "key focus: \(host.heard)")
    }
    host.releaseKey(host.heldKeys.removeValue(forKey: key.keyCode)!, key)
    check(
      host.heard.last?.hasPrefix(" @2 ") == true && host.heard.last?.hasSuffix(" up") == true,
      "a repeat moved the release: \(host.heard)")
  }
}
