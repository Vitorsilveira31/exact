// Only the current session can advance the preview. A lens change during
// capture or review selects the next session without disturbing this shot.
final class CameraPreview<Camera: AnyObject> {
  enum State: String {
    case closed, starting, live, taking
    case held = "review"
  }
  private(set) var state = State.closed
  private(set) var camera: Camera?
  private var front: Bool?
  var background = false

  func select(_ lens: Bool) -> Bool {
    guard front != lens else { return false }
    front = lens
    return state != .taking && state != .held
  }

  func open(_ make: (Bool) -> Camera) -> Camera? {
    guard let front, !background, state == .closed else { return nil }
    state = .starting
    let next = make(front)
    camera = next
    return next
  }

  func ready(_ source: Camera) -> Bool {
    guard camera === source, state == .starting else { return false }
    state = .live
    return true
  }

  func shutter() -> Camera? {
    guard state == .live else { return nil }
    state = .taking
    return camera
  }

  func hold(_ source: Camera) -> Bool {
    guard camera === source, state == .taking else { return false }
    state = .held
    return true
  }

  func retake() -> Bool {
    guard state == .held else { return false }
    state = .closed
    return true
  }

  func close() {
    camera = nil
    if state != .held { state = .closed }
  }

  func destroy() {
    front = nil
    close()
  }
}
