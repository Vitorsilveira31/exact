import ExactAppModules
import ExactModules
import Foundation

final class OutlineModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    [FolderOutline.tag: FolderOutline.factory { _, events in FolderOutline(events: events) }]
  }
}

private final class FolderRow: NSObject {
  let folder: Folder
  let children: [FolderRow]

  private init(_ folder: Folder, _ children: [FolderRow]) {
    self.folder = folder
    self.children = children
  }

  static func roots(_ props: LocalOutline_FolderOutline.Props) throws -> [FolderRow] {
    let items = props.items
    guard items.count <= 32, props.expanded.count <= 32 else {
      throw ModuleCallError.declaredRefusal(reason: "Use at most 32 folders and 32 expanded IDs.")
    }
    let ids = Set(items.map(\.id))
    guard !ids.contains(""), ids.count == items.count else {
      throw ModuleCallError.declaredRefusal(reason: "Give each folder a unique, nonempty ID.")
    }
    let groups = Dictionary(grouping: items, by: \.parent)
    // Each ID has one parent, so a cycle cannot be reached from a root.
    var reached = 0
    func children(of id: String) -> [FolderRow] {
      (groups[id] ?? []).map {
        reached += 1
        return FolderRow($0, children(of: $0.id))
      }
    }
    let roots = children(of: "")
    guard reached == items.count else {
      throw ModuleCallError.declaredRefusal(reason: "Give each folder a path to an empty parent.")
    }
    return roots
  }
}

#if os(macOS)
  import AppKit

  private final class FolderOutline: LocalOutline_FolderOutline {
    private let scroll = NSScrollView()
    private let folders = Folders()
    override var view: NSView { scroll }
    override var keyView: NSView? { folders.list }

    override init(events: ExactNativeEvents) {
      super.init(events: events)
      scroll.hasVerticalScroller = true
      scroll.documentView = folders.list
      folders.toggle = { [weak self] id in try? self?.emitToggled(id) }
    }

    override func update(_ props: Props) throws {
      folders.show(try FolderRow.roots(props), expanded: Set(props.expanded))
    }

    override func destroy() {
      folders.toggle = nil
      folders.list.delegate = nil
      folders.list.dataSource = nil
      scroll.documentView = nil
    }
  }

  @MainActor
  private final class Folders: NSObject, NSOutlineViewDataSource, NSOutlineViewDelegate {
    let list = NSOutlineView()
    var toggle: ((String) -> Void)?
    private var roots: [FolderRow] = []
    private var applying = false

    override init() {
      super.init()
      let column = NSTableColumn(identifier: .init("name"))
      list.addTableColumn(column)
      list.outlineTableColumn = column
      list.headerView = nil
      list.style = .sourceList
      list.autoresizingMask = [.width]
      list.dataSource = self
      list.delegate = self
    }

    func show(_ rows: [FolderRow], expanded: Set<String>) {
      let selection = list.selectedRow
      let chosen = (list.item(atRow: selection) as? FolderRow)?.folder.id
      applying = true
      defer { applying = false }
      roots = rows
      list.reloadData()
      var index = 0
      var selected: Int?
      while index < list.numberOfRows {
        let row = list.item(atRow: index) as! FolderRow
        if chosen == row.folder.id { selected = index }
        if !row.children.isEmpty && expanded.contains(row.folder.id) {
          list.expandItem(row)
        }
        index += 1
      }
      if selection >= 0 && list.numberOfRows > 0 {
        let index = selected ?? min(selection, list.numberOfRows - 1)
        list.selectRowIndexes([index], byExtendingSelection: false)
      }
    }

    private func children(_ item: Any?) -> [FolderRow] {
      (item as? FolderRow)?.children ?? roots
    }

    func outlineView(_ view: NSOutlineView, numberOfChildrenOfItem item: Any?) -> Int {
      children(item).count
    }

    func outlineView(_ view: NSOutlineView, child index: Int, ofItem item: Any?) -> Any {
      children(item)[index]
    }

    func outlineView(_ view: NSOutlineView, isItemExpandable item: Any) -> Bool {
      !children(item).isEmpty
    }

    func outlineView(_ view: NSOutlineView, viewFor column: NSTableColumn?, item: Any) -> NSView? {
      NSTextField(labelWithString: (item as! FolderRow).folder.name)
    }

    func outlineView(_ view: NSOutlineView, shouldExpandItem item: Any) -> Bool {
      if applying { return true }
      toggle?((item as! FolderRow).folder.id)
      return false
    }

    func outlineView(_ view: NSOutlineView, shouldCollapseItem item: Any) -> Bool {
      outlineView(view, shouldExpandItem: item)
    }
  }
#else
  import UIKit

  private final class FolderOutline: LocalOutline_FolderOutline {
    private let list = UICollectionView(
      frame: .zero,
      collectionViewLayout: UICollectionViewCompositionalLayout.list(
        using: .init(appearance: .sidebar)))
    private var rows: [String: FolderRow] = [:]
    override var view: UIView { list }

    private lazy var data = makeDataSource()

    private func makeDataSource() -> UICollectionViewDiffableDataSource<Int, String> {
      let cell = UICollectionView.CellRegistration<UICollectionViewListCell, FolderRow> {
        [weak self] cell, _, row in
        var label = cell.defaultContentConfiguration()
        label.text = row.folder.name
        cell.contentConfiguration = label
        let id = row.folder.id
        cell.accessories =
          row.children.isEmpty
          ? []
          : [
            .outlineDisclosure { [weak self] in
              guard let self, self.rows[id]?.children.isEmpty == false else { return }
              try? self.emitToggled(id)
            }
          ]
      }
      let data = UICollectionViewDiffableDataSource<Int, String>(collectionView: list) {
        [weak self] list, path, id in
        guard let row = self?.rows[id] else { return nil }
        return list.dequeueConfiguredReusableCell(using: cell, for: path, item: row)
      }
      list.allowsSelection = false
      return data
    }

    override func update(_ props: Props) throws {
      let roots = try FolderRow.roots(props)
      let expanded = Set(props.expanded)
      var section = NSDiffableDataSourceSectionSnapshot<String>()
      var changed: [String] = []
      let previous = rows
      rows.removeAll(keepingCapacity: true)
      func append(_ row: FolderRow, to parent: String?) {
        let id = row.folder.id
        rows[id] = row
        if let old = previous[id],
          old.folder.name != row.folder.name || old.children.isEmpty != row.children.isEmpty
        {
          changed.append(id)
        }
        section.append([id], to: parent)
        for child in row.children { append(child, to: id) }
        if !row.children.isEmpty && expanded.contains(id) { section.expand([id]) }
      }
      for root in roots { append(root, to: nil) }
      data.apply(section, to: 0, animatingDifferences: false)
      if !changed.isEmpty {
        var snapshot = data.snapshot()
        snapshot.reconfigureItems(changed.filter { snapshot.indexOfItem($0) != nil })
        data.apply(snapshot, animatingDifferences: false)
      }
    }

    override func destroy() {
      rows.removeAll()
      list.dataSource = nil
    }
  }
#endif
