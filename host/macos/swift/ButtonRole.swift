class MacRoleCell: MacTitleCell {
  var destructive = false
}

@MainActor func macButtonRole(_ face: MacButtonFace, _ snapshot: Snapshot, _ id: UInt32) {
  let row: ExactSceneButtonFace? = snapshot.row(id, .buttonface)
  let destructive = (row?.flags ?? 0) & 128 != 0
  guard let cell = face.cell as? MacRoleCell, cell.destructive != destructive else { return }
  cell.destructive = destructive
  let button = NSButton()
  button.cell = cell
  button.hasDestructiveAction = destructive
  face.invalidateDisplay()
}
