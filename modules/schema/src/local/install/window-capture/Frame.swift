import CoreMedia
import CoreVideo
import Dispatch
import Metal
import OSLog

struct WindowFrame: ~Copyable {
  let captureTime: CMTime
  let pixelFormat: OSType
  let texture: any MTLTexture
  let validRect: CGRect
  fileprivate let pixelBuffer: CVPixelBuffer
  fileprivate let slots: DispatchSemaphore

  init(
    captureTime: CMTime, texture: any MTLTexture, validRect: CGRect, pixelBuffer: CVPixelBuffer,
    slots: DispatchSemaphore
  ) {
    self.captureTime = captureTime
    self.pixelFormat = CVPixelBufferGetPixelFormatType(pixelBuffer)
    self.texture = texture
    self.validRect = validRect
    self.pixelBuffer = pixelBuffer
    self.slots = slots
  }

  func keep() -> KeptWindowFrame? {
    guard slots.wait(timeout: .now()) == .success else { return nil }
    return KeptWindowFrame(self)
  }
}

// The buffer pins the surface. Consumers may only read it.
final class KeptWindowFrame: @unchecked Sendable {
  let captureTime: CMTime
  let pixelFormat: OSType
  let texture: any MTLTexture
  let validRect: CGRect
  let pixelBuffer: CVPixelBuffer
  private let slots: DispatchSemaphore

  fileprivate init(_ frame: borrowing WindowFrame) {
    captureTime = frame.captureTime
    pixelFormat = frame.pixelFormat
    texture = frame.texture
    validRect = frame.validRect
    pixelBuffer = frame.pixelBuffer
    slots = frame.slots
  }

  deinit { slots.signal() }
}

protocol WindowFrameConsumer: Sendable {
  func consume(_ frame: borrowing WindowFrame)
}

struct FrameProbe: WindowFrameConsumer {
  private let log = Logger(subsystem: "window-capture", category: "frames")

  func consume(_ frame: borrowing WindowFrame) {
    let seconds = frame.captureTime.seconds
    let width = Int(frame.validRect.width)
    let height = Int(frame.validRect.height)
    log.debug("Window frame at \(seconds)s, \(width) × \(height) pixels")
  }
}
