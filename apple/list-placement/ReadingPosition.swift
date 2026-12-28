import UIKit

private func placesListRows(_: some UIView, _: UInt32) -> Bool { false }
private func materialMountTargetHook(_: some UIView, _ view: UIView) -> UIView { view }
private func boxEdgeContent(_ view: some UIView) -> UIView { view }
private func endRevealActive(_: some UIScrollView) -> Bool { false }

extension SessionView {
  @MainActor final class ReadingPosition {
    struct Row {
      let id: UInt32
      let generation: UInt32
      let top: CGFloat
    }
    private weak var scroll: UIScrollView?
    private let rows: [Row]
    private let size: CGSize
    private let inset: UIEdgeInsets
    private let resizing: Bool
    private var placed: (offset: CGFloat, top: CGFloat, size: CGSize, content: CGSize)
    private static let key = unsafeBitCast(ReadingPosition.self, to: UnsafeRawPointer.self)

    init(_ scroll: UIScrollView, rows: [Row], resizing: Bool) {
      self.scroll = scroll
      self.rows = rows
      size = scroll.bounds.size
      inset = scroll.adjustedContentInset
      self.resizing = resizing
      placed = Self.place(of: scroll)
      if resizing {
        // A fold can clamp the list or change its safe area several times
        // before the final width arrives. Keep the first reading throughout.
        objc_setAssociatedObject(scroll, Self.key, self, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
        scroll.panGestureRecognizer.addTarget(self, action: #selector(cancel))
        DispatchQueue.main.asyncAfter(deadline: .now() + 1) { [weak self] in self?.cancel() }
      }
    }

    static func saved(on scroll: UIScrollView) -> ReadingPosition? {
      objc_getAssociatedObject(scroll, key) as? ReadingPosition
    }

    private static func place(of scroll: UIScrollView) -> (CGFloat, CGFloat, CGSize, CGSize) {
      (
        scroll.contentOffset.y, scroll.adjustedContentInset.top, scroll.bounds.size,
        scroll.contentSize
      )
    }

    /// Whether the list moved on its own, as a tap on the status bar moves it. While the
    /// list and its content keep their size, UIKit moves it only by a new inset or to its end.
    var scrolledAway: Bool {
      guard let scroll, scroll.bounds.size == placed.size, scroll.contentSize == placed.content
      else { return false }
      let inset = scroll.adjustedContentInset
      let end = scroll.contentSize.height + inset.bottom - scroll.bounds.height
      return [placed.offset, placed.offset + placed.top - inset.top].allSatisfy {
        abs(max(-inset.top, min(end, $0)) - scroll.contentOffset.y) >= 1
      }
    }

    /// Whether the scroll view still shows one of the rows. A recycled one shows others.
    func holdsRow(in host: SessionView) -> Bool {
      rows.contains { host.snapshot?.node($0.id)?.generation == $0.generation }
    }

    @objc func cancel() {
      guard let scroll, Self.saved(on: scroll) === self else { return }
      scroll.panGestureRecognizer.removeTarget(self, action: #selector(cancel))
      objc_setAssociatedObject(scroll, Self.key, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    }

    func restore(in host: SessionView) {
      guard let scroll else { return }
      defer { placed = Self.place(of: scroll) }
      let current = scroll.adjustedContentInset
      guard resizing || (scroll.bounds.size == size && current == inset) else { return }
      for row in rows {
        guard let view = host.views[row.id], view.isDescendant(of: scroll),
          host.snapshot?.node(row.id)?.generation == row.generation
        else { continue }
        let box = view.convert(view.bounds, to: scroll)
        guard box.height > 0, !view.isHidden, view.alpha > 0 else { continue }
        // If the text lost a line, keep at least one pixel of the row visible.
        let pixel = 1 / max(1, scroll.traitCollection.displayScale)
        let top = resizing ? max(row.top, pixel - box.height) : row.top
        let end = scroll.contentSize.height + current.bottom - scroll.bounds.height
        let y = box.minY - top - current.top
        let clamped = max(-current.top, min(end, y))
        if clamped != scroll.contentOffset.y { scroll.contentOffset.y = clamped }
        return
      }
    }
  }

  func readingPosition(_ id: UInt32, resizing: Bool) -> ReadingPosition? {
    guard let scroll = scrollPort(views[id]) else { return nil }
    var revealing = endRevealActive(scroll)
    if #available(iOS 17.4, *) { revealing = revealing || scroll.isScrollAnimating }
    var saved = ReadingPosition.saved(on: scroll)
    if let old = saved, revealing || old.scrolledAway || !old.holdsRow(in: self) {
      old.cancel()
      saved = nil
    }
    guard !revealing, scroll.maximumZoomScale == 1,
      !scroll.isTracking, !scroll.isDragging, !scroll.isDecelerating, !placesListRows(self, id)
    else { return nil }
    if let saved { return saved }
    let port = scroll.bounds.inset(by: scroll.adjustedContentInset)
    guard port.minY > 0, !port.isEmpty else { return nil }

    // Descend through a row cut by the top edge. If all its children are
    // above the port, only its padding remains. Keep looking among its siblings.
    var rows: [ReadingPosition.Row] = []
    func add(_ id: UInt32, _ y: CGFloat) {
      guard let node = snapshot?.node(id) else { return }
      rows.append(.init(id: id, generation: node.generation, top: y - port.minY))
    }
    func collect(in parent: UIView) {
      var hasChildren = false
      for view in boxEdgeContent(materialMountTargetHook(self, parent)).subviews {
        guard let id = UInt32(exactly: view.tag), views[id] === view else { continue }
        hasChildren = true
        guard !view.isHidden, view.alpha > 0 else { continue }
        let box = view.convert(view.bounds, to: scroll)
        guard !box.intersection(port).isEmpty else { continue }
        if box.minY < port.minY, !(view is UIScrollView) {
          collect(in: view)
        } else {
          add(id, box.minY)
        }
      }
      if !hasChildren && parent !== scroll {
        let y = parent.convert(parent.bounds, to: scroll).minY
        add(UInt32(parent.tag), y)
      }
    }
    collect(in: scroll)
    guard !rows.isEmpty else { return nil }
    rows.sort { $0.top < $1.top }
    return ReadingPosition(scroll, rows: rows, resizing: resizing)
  }
}
