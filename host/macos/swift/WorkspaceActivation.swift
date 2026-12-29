final class MacWorkspaceTable: NSTableView {
  fileprivate var press: (index: Int, row: (UInt32, UInt32))?

  override func mouseDown(with event: NSEvent) {
    let index = row(at: convert(event.locationInWindow, from: nil))
    let row = (delegate as? MacDataTable)?.target(at: index)
    let first = press
    press = nil
    if event.clickCount == 1 {
      press = row.map { (index, $0) }
    } else if event.clickCount == 2, let first, index == first.index {
      // Let AppKit select a neighbour, but ignore a replacement under the first click.
      guard let row, row == first.row else { return }
      press = first
    }
    super.mouseDown(with: event)
  }
}

extension MacDataTable {
  func installActivation() {
    table.target = self
    table.doubleAction = #selector(activateRow)
  }

  fileprivate func target(at index: Int) -> (UInt32, UInt32)? {
    guard !applying, rows.indices.contains(index) else { return nil }
    return (rows[index].id, rows[index].generation)
  }

  @objc private func activateRow() {
    guard let pressed = table.press?.row, let current = target(at: table.clickedRow),
      current == pressed
    else { return }
    host?.postDoubleClick(current.0, generation: current.1)
  }
}
