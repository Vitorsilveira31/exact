import UIKit

@MainActor func syncListSelection(
  _ host: SessionView, _ touched: Set<UInt32>, _ ancestors: Set<UInt32>
) {
  guard let scene = host.snapshot else { return }
  for id in touched.union(ancestors) {
    guard let scroll = host.views[id] as? UIScrollView else { continue }
    let current = selectionPan(scroll)
    guard host.accessState(id) & SceneState.boundList != 0 else {
      current?.detach(scroll)
      continue
    }
    let pan = current ?? SelectionPan(scroll)
    pan.update(host, scene, id, scroll)
  }
}

@MainActor private func selectionPan(_ scroll: UIScrollView) -> SelectionPan? {
  scroll.gestureRecognizers?.first { $0 is SelectionPan } as? SelectionPan
}

@MainActor func resetListSelection(_ scroll: UIScrollView) {
  selectionPan(scroll)?.detach(scroll)
}

@MainActor func selectingListRow(_ host: SessionView, _ id: UInt32) -> Bool {
  host.accessState(id) & SceneState.selectionMode != 0
}

/// The scroll view keeps its own content offset. Each cell presents only the
/// leading accessory, leaving the authored row and its accessibility element intact.
final class SelectionPan: UIPanGestureRecognizer {
  struct Row {
    let id: UInt32
    let generation: UInt32
    let frame: CGRect
    let selected: Bool
    let enabled: Bool

    func contains(_ y: CGFloat) -> Bool {
      frame.minY <= y && y < frame.maxY
    }
  }

  private var rows: [Row] = []
  private var cells: [UICollectionViewListCell] = []
  private var drag: (y: CGFloat, selecting: Bool)?
  /// How far below the top of the scroll view the fingers are.
  private var finger: CGFloat = 0
  private var link: CADisplayLink?
  private let originalLimit: Int

  init(_ scroll: UIScrollView) {
    originalLimit = scroll.panGestureRecognizer.maximumNumberOfTouches
    super.init(target: nil, action: nil)
    minimumNumberOfTouches = 2
    maximumNumberOfTouches = 2
    addTarget(self, action: #selector(pan))
    scroll.panGestureRecognizer.maximumNumberOfTouches = 1
    scroll.addGestureRecognizer(self)
  }

  func detach(_ scroll: UIScrollView) {
    drag = nil
    if let link {
      link.invalidate()
      self.link = nil
      // The next scene is being applied now. Report the end of the scroll after it.
      let host = scroll.delegate as? SessionView
      DispatchQueue.main.async { [weak host] in
        host?.enqueueAutoScroll(scroll, interactive: false)
      }
    }
    for cell in cells { cell.removeFromSuperview() }
    scroll.panGestureRecognizer.maximumNumberOfTouches = originalLimit
    scroll.removeGestureRecognizer(self)
  }

  func update(_ host: SessionView, _ scene: Snapshot, _ list: UInt32, _ scroll: UIScrollView) {
    let rtl = (scene.node(list)?.flags ?? 0) & SceneFlag.layoutRtl != 0
    let raise = !scroll.subviews.suffix(cells.count).allSatisfy { $0 is UICollectionViewListCell }
    let under = drag.flatMap { drag in rows.first { $0.contains(drag.y) } }
    rows.removeAll(keepingCapacity: true)
    var count = 0
    for wrapper in scene.children(list) {
      guard let id = scene.firstChild(wrapper), let node = scene.node(id),
        let frame = scene.node(wrapper)?.frame,
        frame.height > 0
      else { continue }
      let state = host.accessState(id)
      let row = Row(
        id: id, generation: node.generation, frame: frame,
        selected: state & SceneState.selected != 0,
        enabled: node.flags & SceneFlag.disabled == 0 && !scene.inert(id))
      rows.append(row)
      // A row above can get its real height during the drag and move the others.
      if let under, under.id == id, under.generation == row.generation, let y = drag?.y {
        drag?.y = min(y + frame.minY - under.frame.minY, frame.maxY.nextDown)
      }
      guard state & SceneState.selectionMode != 0 else { continue }
      if count == cells.count {
        let cell = UICollectionViewListCell(frame: .zero)
        cell.accessories = [.multiselect(displayed: .always)]
        cell.backgroundConfiguration = .clear()
        cell.accessibilityElementsHidden = true
        cell.addGestureRecognizer(UITapGestureRecognizer(target: self, action: #selector(tap)))
        scroll.addSubview(cell)
        cells.append(cell)
      } else if raise {
        scroll.bringSubviewToFront(cells[count])
      }
      let cell = cells[count]
      cell.isUserInteractionEnabled = row.enabled
      cell.alpha = row.enabled ? 1 : 0.4
      cell.semanticContentAttribute = rtl ? .forceRightToLeft : .forceLeftToRight
      cell.frame = CGRect(
        x: rtl ? frame.maxX - 44 : frame.minX, y: frame.minY, width: 44, height: frame.height)
      if cell.isSelected != row.selected { cell.isSelected = row.selected }
      count += 1
    }
    while cells.count > count { cells.removeLast().removeFromSuperview() }
  }

  @objc private func tap(_ gesture: UITapGestureRecognizer) {
    guard let host = (view as? UIScrollView)?.delegate as? SessionView,
      let row = rows.first(where: { $0.frame.contains(gesture.location(in: view)) })
    else { return }
    set(row, !row.selected, host)
  }

  @objc private func pan() {
    sweep(state, location(in: view).y, translation(in: view).y)
  }

  func sweep(_ state: State, _ y: CGFloat, _ translation: CGFloat) {
    guard let scroll = view as? UIScrollView, let host = scroll.delegate as? SessionView
    else { return }
    switch state {
    case .began:
      rest()
      let start = y - translation
      guard let row = rows.first(where: { $0.contains(start) }), row.enabled else { return }
      drag = (start, !row.selected)
    case .changed, .ended:
      break
    default:
      return rest()
    }
    guard let (last, selecting) = drag else { return }
    finger = y - scroll.bounds.minY
    if state == .ended {
      rest()
    } else {
      // Stay in the built rows: the next ones are selected when they have arrived.
      let bottom = rows.last?.frame.maxY.nextDown ?? last
      drag = (max(min(y, bottom), rows.first?.frame.minY ?? last), selecting)
      follow()
    }
    // Skip the row occupied by the previous sample. Crossing it again can
    // succeed if a collection edit freed space in a bounded selection.
    let crossed = rows.filter {
      $0.enabled && $0.selected != selecting && (state == .began || !$0.contains(last))
        && $0.frame.maxY > min(last, y) && $0.frame.minY <= max(last, y)
    }
    for row in y < last ? crossed.reversed() : crossed {
      set(row, selecting, host)
    }
  }

  private func rest() {
    drag = nil
    follow()
  }

  private func follow() {
    guard let scroll = view as? UIScrollView, let host = scroll.delegate as? SessionView
    else { return }
    if speed(scroll) == 0 {
      guard let link else { return }
      link.invalidate()
      self.link = nil
      host.enqueueAutoScroll(scroll, interactive: false)
    } else if link == nil {
      link = CADisplayLink(target: self, selector: #selector(tick))
      link?.add(to: .main, forMode: .common)
    }
  }

  /// Points per second while the fingers are near the top or the bottom of the visible part.
  /// The curve is that of a row that is dragged to a new place.
  private func speed(_ scroll: UIScrollView) -> CGFloat {
    let inset = scroll.adjustedContentInset
    let height = scroll.bounds.height - inset.top - inset.bottom
    let band = min(32, height * 0.4)
    guard drag != nil, band > 0 else { return 0 }
    let (above, below) = (finger - inset.top, inset.top + height - finger)
    let depth = min(1, 1 - min(above, below) / band)
    return depth <= 0 ? 0 : (above < below ? -720 : 720) * (0.25 + 0.75 * depth * depth)
  }

  @objc private func tick(_ link: CADisplayLink) {
    guard view != nil else { return link.invalidate() }
    scroll(for: min(0.032, link.targetTimestamp - link.timestamp))
  }

  func scroll(for seconds: Double) {
    guard let scroll = view as? UIScrollView, let host = scroll.delegate as? SessionView
    else { return }
    let inset = scroll.adjustedContentInset
    let end = max(-inset.top, scroll.contentSize.height + inset.bottom - scroll.bounds.height)
    let next = min(end, max(-inset.top, scroll.contentOffset.y + speed(scroll) * seconds))
    if next != scroll.contentOffset.y {
      scroll.contentOffset.y = next
      host.enqueueAutoScroll(scroll, interactive: true)
    }
    sweep(.changed, scroll.bounds.minY + finger, 0)
  }

  private func set(_ row: Row, _ selected: Bool, _ host: SessionView) {
    guard let scene = host.snapshot, !scene.inert(row.id),
      let node = scene.node(row.id), node.generation == row.generation,
      node.flags & SceneFlag.disabled == 0,
      let input = scene.nativeTarget(row.id)
    else { return }
    host.nativeInput(input, .controlchange, value: String(selected))
  }
}
