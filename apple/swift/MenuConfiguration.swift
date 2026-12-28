import UIKit

@MainActor func menuConfiguration(_ snapshot: Snapshot, _ id: UInt32) -> UIButton.Configuration {
  var face = UIButton.Configuration.plain()
  let sizeRow: ExactSceneButtonFace? = snapshot.row(id, .buttonface)
  switch sizeRow?.control_size {
  case 1: face.buttonSize = .mini
  case 2: face.buttonSize = .small
  case 3: face.buttonSize = .medium
  case 4, 5: face.buttonSize = .large
  default: break
  }
  return face
}
