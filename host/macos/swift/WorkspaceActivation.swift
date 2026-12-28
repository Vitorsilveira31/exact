extension MacDataTable {
  func installActivation() {
    table.target = self
    table.doubleAction = #selector(activateRow)
  }

  @objc private func activateRow() {
    let index = table.clickedRow
    guard !applying, rows.indices.contains(index) else { return }
    let row = rows[index]
    host?.postDoubleClick(row.id, generation: row.generation)
  }
}
