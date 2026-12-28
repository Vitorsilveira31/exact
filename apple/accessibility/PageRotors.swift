import UIKit

extension SceneContent: ListRotorScope {
  override var accessibilityCustomRotors: [UIAccessibilityCustomRotor]? {
    get { host?.listRotors(in: self) }
    set { super.accessibilityCustomRotors = newValue }
  }
}
