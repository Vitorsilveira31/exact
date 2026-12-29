import UIKit

/// UIKit owns the outline accessory. The scene button owns the tap and the VoiceOver action.
@MainActor private final class SectionAccessory: UICollectionViewListCell {
  var open = false {
    didSet { if oldValue != open { setNeedsUpdateConfiguration() } }
  }

  override var configurationState: UICellConfigurationState {
    var state = super.configurationState
    state.isExpanded = open
    return state
  }

  override init(frame: CGRect) {
    super.init(frame: frame)
    isUserInteractionEnabled = false
    isAccessibilityElement = false
    accessibilityElementsHidden = true
    backgroundConfiguration = .clear()
    accessories = [.outlineDisclosure(options: .init(style: .header))]
    autoresizingMask = [.flexibleWidth, .flexibleHeight]
  }

  required init?(coder: NSCoder) { fatalError() }
}

@MainActor func syncSectionAccessory(
  _ view: UIView, _ snapshot: Snapshot, _ id: UInt32, _ state: UInt32
) {
  guard state & (SceneState.expanded | SceneState.collapsed) != 0,
    let site: ExactSceneSite = snapshot.row(id, .site), site.grouped_edges & (1 << 12) != 0
  else {
    clearSectionAccessory(view)
    return
  }
  let cell =
    view.subviews.first { $0 is SectionAccessory } as? SectionAccessory
    ?? SectionAccessory(frame: view.bounds)
  cell.semanticContentAttribute = view.semanticContentAttribute
  cell.open = state & SceneState.expanded != 0
  if cell.superview == nil { view.addSubview(cell) }
}

@MainActor func clearSectionAccessory(_ view: UIView) {
  view.subviews.first { $0 is SectionAccessory }?.removeFromSuperview()
}
