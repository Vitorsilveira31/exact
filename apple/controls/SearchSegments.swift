import UIKit

func isSearchSegments(_ view: UIView) -> Bool { view is SearchSegments }

@objc(ExactSearchSegments) final class SearchSegments: UISegmentedControl {
  func removeOptions() {
    removeAction(identifiedBy: .init("ExactSearchChoice"), for: .valueChanged)
    removeAllSegments()
  }

  func apply(_ host: SessionView, _ id: UInt32) {
    guard let scene = host.snapshot, let node = scene.node(id) else { return }
    let generation = node.generation
    let (titles, enabled, selected) = scene.searchOptions(id)
    if titles != (0..<numberOfSegments).map({ titleForSegment(at: $0) ?? "" }) {
      removeAllSegments()
      for (i, title) in titles.enumerated() {
        insertSegment(withTitle: title, at: i, animated: false)
      }
    }
    for (i, on) in enabled.enumerated() where isEnabledForSegment(at: i) != on {
      setEnabled(on, forSegmentAt: i)
    }
    selectedSegmentIndex = selected
    accessibilityLabel = scene.name(id)
    isEnabled = node.flags & SceneFlag.disabled == 0
    addAction(
      UIAction(identifier: .init("ExactSearchChoice")) { [weak host, weak self] _ in
        guard let host, let self, host.views[id] === self, let scene = host.snapshot else { return }
        if let value = scene.searchChoice(
          id, generation, self.selectedSegmentIndex, restore: { self.selectedSegmentIndex = $0 })
        {
          host.deliverSelectValue(id, value)
        }
      }, for: .valueChanged)
  }
}
