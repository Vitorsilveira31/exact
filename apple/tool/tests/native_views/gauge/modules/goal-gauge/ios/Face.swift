import SwiftUI
import UIKit

final class GoalFace: UIView {
  func show(_ ring: Ring) {
    let configuration = UIHostingConfiguration { ring }.margins(.all, 0)
    if let content = subviews.first as? UIContentView {
      content.configuration = configuration
    } else {
      let content = configuration.makeContentView()
      content.frame = bounds
      content.autoresizingMask = [.flexibleWidth, .flexibleHeight]
      content.accessibilityElementsHidden = true
      addSubview(content)
      isAccessibilityElement = true
      accessibilityTraits = .staticText
    }
    accessibilityLabel = ring.label
    accessibilityValue = ring.spoken
  }
}
