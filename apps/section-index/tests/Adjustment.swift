import UIKit

@main
struct Adjustment {
  @MainActor static func main() {
    let control = IndexControl(frame: CGRect(x: 0, y: 0, width: 24, height: 200))
    var keys: [String] = []
    control.jump = { keys.append($0) }
    let search = IndexControl.Entry(label: "Search", key: "")
    let a = IndexControl.Entry(label: "あ", key: "a1")
    control.setEntries([search, a, .init(label: "か", key: "k1"), .init(label: "さ", key: "s1")])
    precondition(
      control.isAccessibilityElement && control.accessibilityTraits.contains(.adjustable))
    precondition(control.accessibilityValue == "Search")
    precondition(!control.isOpaque)
    precondition(control.track(y: 75, began: true))
    precondition(control.track(y: 80, began: false))
    precondition(control.track(y: 225, began: false))
    precondition(keys == ["a1", "s1"])

    control.setEntries([search, a, .init(label: "さ", key: "s2")])
    precondition(control.accessibilityValue == "さ")
    precondition(control.accessibilityActivate())
    control.accessibilityIncrement()
    control.accessibilityDecrement()
    control.accessibilityDecrement()
    control.accessibilityDecrement()
    precondition(keys == ["a1", "s1", "s2", "a1", ""])
    precondition(control.track(y: -10, began: true))
    control.setEntries([])
    precondition(!control.isAccessibilityElement && !control.accessibilityActivate())
    precondition(!control.track(y: 0, began: false))
    precondition(keys == ["a1", "s1", "s2", "a1", "", ""])
  }
}
