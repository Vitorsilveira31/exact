import UIKit

/// The tab list of a page's header. The navigation item keeps the title for Back and its menu.
private final class TitleSegments: RepeatTapSegments, ProjectedTitle {
  struct Tab: Equatable {
    let id, generation, flags: UInt32
    let spec: String
  }

  var previous: UIView?
  private weak var host: SessionView?
  private var tabs: [Tab] = []
  private var selection = UISegmentedControl.noSegment

  init(_ host: SessionView) {
    self.host = host
    super.init(frame: .zero)
    addTarget(self, action: #selector(choose), for: .valueChanged)
  }
  required init?(coder: NSCoder) { nil }

  func show(_ next: [Tab], on host: SessionView) {
    guard next != tabs else { return }
    tabs = next
    while numberOfSegments > tabs.count {
      removeSegment(at: numberOfSegments - 1, animated: false)
    }
    for (i, tab) in tabs.enumerated() {
      let (title, symbol, label) = decodeChromeItemSpec(tab.spec)
      if i == numberOfSegments { insertSegment(withTitle: "", at: i, animated: false) }
      // The label belongs to this copy of a shared image. VoiceOver reads it for the segment.
      let icon = title.isEmpty ? host.symbolImage(symbol) : nil
      if let image = icon?.withRenderingMode(.alwaysTemplate) {
        image.accessibilityLabel = label
        setImage(image, forSegmentAt: i)
      } else {
        setTitle(title.isEmpty ? label : title, forSegmentAt: i)
      }
      setEnabled(tab.flags & (1 << 1) == 0, forSegmentAt: i)
    }
    selection = tabs.firstIndex { $0.flags & (1 << 9) != 0 } ?? UISegmentedControl.noSegment
    if selectedSegmentIndex != selection { selectedSegmentIndex = selection }
  }

  @objc private func choose() {
    let index = selectedSegmentIndex
    // The app can decline a change. Only a published selection sticks.
    if index != selection { selectedSegmentIndex = selection }
    guard tabs.indices.contains(index), let host, let scene = host.snapshot,
      scene.acceptsTarget(tabs[index].id, generation: tabs[index].generation)
    else { return }
    host.dispatchPress(tabs[index].id, generation: tabs[index].generation, snapshot: scene)
  }
}

@MainActor func projectTitleSegments(
  _ host: SessionView, _ controller: UIViewController, _ ids: [UInt32], in scene: Snapshot
) {
  let item = controller.navigationItem
  let current = item.titleView as? TitleSegments
  guard let first = ids.first, let row: ExactSceneChromeItem = scene.row(first, .chromeitem) else {
    if current != nil { setTitleView(item, nil) }
    return
  }
  let control = current ?? TitleSegments(host)
  setTitleView(item, control)
  control.show(
    ids.compactMap { id in
      guard let row: ExactSceneChromeItem = scene.row(id, .chromeitem), let node = scene.node(id)
      else { return nil }
      return .init(
        id: id, generation: node.generation, flags: row.flags,
        spec: host.chromeSideText(.chromeitem, id))
    }, on: host)
  let named: ExactSceneLabel? = scene.row(row.results, .label)
  control.accessibilityLabel = named == nil ? item.title : scene.name(row.results)
}
