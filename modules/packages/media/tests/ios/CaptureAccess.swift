import AVFoundation

// The simulator has no camera. Keep real microphone access for the successful takes.
enum AVCaptureDevice {
  static func requestAccess(
    for type: AVMediaType, completionHandler: @escaping @Sendable (Bool) -> Void
  ) {
    let denied = UserDefaults.standard.string(forKey: "denyCapture")
    if type == .video {
      completionHandler(denied != "camera")
    } else if denied == "microphone" {
      completionHandler(false)
    } else {
      AVFoundation.AVCaptureDevice.requestAccess(for: type, completionHandler: completionHandler)
    }
  }
}
