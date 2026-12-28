/// The engine opens before its session view exists. A disconnected scene stays hidden.
@MainActor
@_cdecl("exact_account_scene_state")
func accountSceneState(
  _ id: UInt64, _ focused: UnsafeMutablePointer<Bool>, _ hidden: UnsafeMutablePointer<Bool>
) {
  for scene in UIApplication.shared.connectedScenes {
    guard let screen = scene.delegate as? AccountOriginStartup, screen.pageID == id else {
      continue
    }
    focused.pointee = scene.activationState == .foregroundActive
    hidden.pointee = scene.activationState == .background
    return
  }
}
