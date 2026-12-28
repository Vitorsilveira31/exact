import AppKit

struct ExactSceneSite { let grouped_edges: UInt32 }
enum SceneTable { case site }
struct Snapshot {
  var count = "128"
  var extra = ""
  var label: String?
  func subtree(_ ids: [UInt32]) -> [UInt32] { [1, 2, 4, 3] }
  func text(_ id: UInt32) -> String {
    [2: "Notes about the garden", 3: count, 4: extra][id] ?? ""
  }
  func name(_ id: UInt32) -> String {
    label ?? [text(2), extra, count].filter { !$0.isEmpty }.joined(separator: " ")
  }
  func row(_ id: UInt32, _ table: SceneTable) -> ExactSceneSite? {
    id == 3 ? ExactSceneSite(grouped_edges: 1 << 11) : nil
  }
}
@MainActor private final class MacDataTable: NSObject, NSTableViewDataSource, NSTableViewDelegate {
  var work = (rowReads: 0, pageReads: 0)
  var rows = [Row]()
  func isSelected(_: UInt32, _: Snapshot) -> Bool { true }
  func numberOfRows(in tableView: NSTableView) -> Int { rows.count }
  func tableView(_ tableView: NSTableView, objectValueFor column: NSTableColumn?, row: Int) -> Any?
  {
    rows[row][column?.identifier.rawValue]
  }
  // Compare the trailing pixels to a complete run drawn independently at the column edge.
  func checkDrawing(_ table: NSTableView, row: Int, selected: Bool, title: String? = nil) {
    let cell = tableView(table, dataCellFor: table.tableColumns[0], row: row) as! NSTextFieldCell
    let font = NSFont.systemFont(ofSize: 12)
    cell.font = font
    cell.backgroundStyle = selected ? .emphasized : .normal
    let digits = NSAttributedString(
      string: "128",
      attributes: [
        .font: NSFont.monospacedDigitSystemFont(ofSize: 12, weight: .regular),
        .foregroundColor: selected
          ? NSColor.alternateSelectedControlTextColor : NSColor.secondaryLabelColor,
      ])
    let frame = NSRect(x: 0, y: 0, width: 78, height: 24)
    let start = frame.maxX - 2 - ceil(digits.size().width)
    let bitmap = NSBitmapImageRep(
      bitmapDataPlanes: nil, pixelsWide: 78, pixelsHigh: 48,
      bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true, isPlanar: false,
      colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
    NSGraphicsContext.saveGraphicsState()
    NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep: bitmap)
    (selected ? NSColor.selectedContentBackgroundColor : NSColor.controlBackgroundColor).setFill()
    NSRect(x: 0, y: 0, width: 78, height: 48).fill()
    cell.drawInterior(withFrame: frame, in: table)
    digits.draw(at: NSPoint(x: start, y: 36 - digits.size().height / 2))
    if let title {
      let text = NSAttributedString(
        string: title, attributes: [.font: font, .foregroundColor: NSColor.labelColor])
      text.draw(at: NSPoint(x: 2, y: 36 - text.size().height / 2))
    }
    NSGraphicsContext.restoreGraphicsState()
    for x in (title == nil ? Int(start) - 1 : 0)..<78 {
      for y in 0..<24 {
        precondition(
          bitmap.colorAt(x: x, y: y) == bitmap.colorAt(x: x, y: y + 24),
          "row \(row) selected \(selected) at \(x),\(y)")
      }
    }
  }
  func check() {
    let window = NSWindow(
      contentRect: NSRect(x: 0, y: 0, width: 180, height: 100), styleMask: [.titled],
      backing: .buffered, defer: false)
    let table = NSTableView(frame: window.contentView!.bounds)
    table.userInterfaceLayoutDirection = .leftToRight
    for title in macTableIDs {
      let column = NSTableColumn(identifier: .init(title))
      column.width = 78
      table.addTableColumn(column)
    }
    window.contentView!.addSubview(table)
    table.dataSource = self
    table.delegate = self
    rows = [
      content(1, 1, Snapshot()), content(2, 1, Snapshot(count: "")),
      content(3, 1, Snapshot(extra: "Shared")), content(4, 1, Snapshot(label: "Inbox")),
    ]
    table.reloadData()
    table.selectRowIndexes([0], byExtendingSelection: false)
    window.orderFront(nil)
    window.makeFirstResponder(table)
    window.display()
    // Cell-based tables expose row and cell proxies through the attribute API.
    func children(_ item: NSObject) -> [NSObject] {
      item.accessibilityAttributeValue(.children) as? [NSObject] ?? []
    }
    let values = children(table).prefix(4).map { row in
      children(row).compactMap { $0.accessibilityAttributeValue(.value) as? String }
    }
    precondition(
      values == [
        ["Notes about the garden 128", ""], ["Notes about the garden", ""],
        ["Notes about the garden Shared 128", "Shared"], ["Inbox", "Notes about the garden"],
      ], "\(values)")
    checkDrawing(table, row: 0, selected: false)
    checkDrawing(table, row: 0, selected: true)
    checkDrawing(table, row: 3, selected: false, title: "Inbox")
    window.orderOut(nil)
  }
}

MainActor.assumeIsolated {
  _ = NSApplication.shared
  let owner = MacDataTable()
  owner.check()
}
