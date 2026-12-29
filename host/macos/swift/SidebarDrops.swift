import AppKit

/// The tab that a drag is over, and where its row was.
private final class SidebarAim {
  static let key = unsafeBitCast(SidebarAim.self, to: UnsafeRawPointer.self)
  weak var item: LocalLinkTransfer?
  let row: NSRect
  let node: UInt32
  let generation: UInt32

  init(_ item: LocalLinkTransfer, _ row: NSRect, _ node: UInt32, _ generation: UInt32) {
    (self.item, self.row, self.node, self.generation) = (item, row, node, generation)
  }
}

/// AppKit highlights the row of a tab that takes the drop. The page chooses the action.
extension MacTabSidebar {
  @objc(outlineView:validateDrop:proposedItem:proposedChildIndex:)
  func outlineView(
    _ list: NSOutlineView, validateDrop info: any NSDraggingInfo, proposedItem item: Any?,
    proposedChildIndex index: Int
  ) -> NSDragOperation {
    let operation = host.draggingUpdated(info)
    let row = list.row(at: list.convert(info.draggingLocation, from: nil))
    guard !operation.isEmpty, row >= 0 else { return [] }
    list.setDropItem(list.item(atRow: row), dropChildIndex: NSOutlineViewDropOnItemIndex)
    return operation
  }

  @objc(outlineView:acceptDrop:item:childIndex:)
  func outlineView(
    _ list: NSOutlineView, acceptDrop info: any NSDraggingInfo, item: Any?, childIndex index: Int
  ) -> Bool {
    host.performDragOperation(info)
  }
}

extension MacTabList {
  override func viewDidMoveToWindow() {
    super.viewDidMoveToWindow()
    registerForDraggedTypes(macDragTypes([.string, .html, .fileURL]))
  }

  override func draggingExited(_ sender: (any NSDraggingInfo)?) {
    super.draggingExited(sender)
    objc_setAssociatedObject(self, SidebarAim.key, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    (delegate as? MacTabSidebar)?.host.draggingExited(sender)
  }

  override func draggingEnded(_ sender: any NSDraggingInfo) {
    (delegate as? MacTabSidebar)?.host.draggingEnded(sender)
  }
}

/// The path of a drag over the sidebar, or nil over the page. When a tab goes away, another can take
/// its place under the pointer. It is no target before the drag leaves that place.
@MainActor func macSidebarDropPath(
  _ host: SessionView, _ point: NSPoint, _ root: NSView, _ scene: Snapshot,
  _ item: LocalLinkTransfer, commit: Bool
) -> DropPath? {
  guard root === host, let sidebar = host.window?.contentViewController as? MacTabSidebar
  else { return nil }
  let list = sidebar.list
  let tab = sidebar.target(at: point)
  var aim = objc_getAssociatedObject(list, SidebarAim.key) as? SidebarAim
  if !commit, aim?.item !== item || aim?.row.contains(list.convert(point, from: nil)) != true {
    aim = tab.map { SidebarAim(item, $0.row, $0.node, $0.generation) }
    objc_setAssociatedObject(list, SidebarAim.key, aim, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  }
  guard let tab else { return nil }
  var path = DropPath(hitRoot: true)
  guard aim?.item === item, aim?.node == tab.node, aim?.generation == tab.generation
  else { return path }
  path.include(tab.node, scene, item, client: root.convert(point, from: nil)) { tab.offset }
  return path
}
