extension MacDataTable {
  struct Accessory: Equatable {
    var digits: String?
    var label = ""

    @MainActor mutating func take(_ id: UInt32, _ text: String, _ snapshot: Snapshot) -> Bool {
      let site: ExactSceneSite? = snapshot.row(id, .site)
      guard let site, site.grouped_edges & (1 << 11) != 0, site.grouped_edges & 256 == 0 else {
        return false
      }
      digits = text
      return true
    }

    mutating func detail(_ parts: [String], _ title: String) -> String {
      label = title
      if let digits, title == (parts + [digits]).joined(separator: " ") {
        label = parts.first ?? ""
      }
      return MacDataTable.details(parts, label)
    }
  }

  // The title cell keeps the full accessible name. Only its drawing splits the two runs.
  func tableView(_ tableView: NSTableView, dataCellFor tableColumn: NSTableColumn?, row: Int)
    -> NSCell?
  {
    guard tableColumn?.identifier.rawValue == "Title", rows.indices.contains(row),
      rows[row].accessory.digits != nil
    else { return tableColumn?.dataCell as? NSCell }
    let cell = CountCell(textCell: rows[row].title)
    cell.accessory = rows[row].accessory
    return cell
  }

  final class CountCell: NSTextFieldCell {
    var accessory: Accessory?

    override func drawInterior(withFrame frame: NSRect, in view: NSView) {
      guard let accessory, let count = accessory.digits else {
        return super.drawInterior(withFrame: frame, in: view)
      }
      let font = font ?? NSFont.systemFont(ofSize: NSFont.systemFontSize)
      let selected = backgroundStyle == .emphasized
      let digits = NSAttributedString(
        string: count,
        attributes: [
          .font: NSFont.monospacedDigitSystemFont(ofSize: font.pointSize, weight: .regular),
          .foregroundColor: selected
            ? NSColor.alternateSelectedControlTextColor : NSColor.secondaryLabelColor,
        ])
      let rtl = view.userInterfaceLayoutDirection == .rightToLeft
      let (end, start) = frame.insetBy(dx: 2, dy: 0).divided(
        atDistance: ceil(digits.size().width), from: rtl ? .minXEdge : .maxXEdge)
      digits.draw(at: NSPoint(x: end.minX, y: end.midY - digits.size().height / 2))
      let paragraph = NSMutableParagraphStyle()
      paragraph.lineBreakMode = .byTruncatingTail
      paragraph.alignment = rtl ? .right : .left
      let label = NSAttributedString(
        string: accessory.label,
        attributes: [
          .font: font, .paragraphStyle: paragraph,
          .foregroundColor: selected
            ? NSColor.alternateSelectedControlTextColor : NSColor.labelColor,
        ])
      let height = label.size().height
      label.draw(
        in: NSRect(
          x: start.minX + (rtl ? 6 : 0), y: start.midY - height / 2,
          width: max(0, start.width - 6), height: height))
    }
  }
}
