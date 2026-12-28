import Foundation
import Metal
import VideoToolbox
import os

private struct Source {
  let device: any MTLDevice
  let slots = DispatchSemaphore(value: 2)

  static func time(_ index: Int) -> CMTime {
    CMTime(value: 601 + Int64(index) * 101, timescale: 6000)
  }

  func send(_ index: Int, to consumer: any WindowFrameConsumer) {
    let full = index >= 16
    let contentWidth = full ? 1920 : index < 12 ? 128 : 256
    let width = full ? 1920 : contentWidth + 192
    let height = full ? 1080 : 240
    let rect =
      full
      ? CGRect(x: 0, y: 0, width: width, height: height)
      : CGRect(x: 32, y: 14, width: contentWidth, height: 128)
    var image: CVPixelBuffer?
    let attributes =
      [
        kCVPixelBufferIOSurfacePropertiesKey: [:] as NSDictionary,
        kCVPixelBufferMetalCompatibilityKey: true,
      ] as CFDictionary
    precondition(
      CVPixelBufferCreate(nil, width, height, kCVPixelFormatType_32BGRA, attributes, &image) == 0)
    let buffer = image!
    let aperture = [
      kCVImageBufferCleanApertureWidthKey: width,
      kCVImageBufferCleanApertureHeightKey: height,
      kCVImageBufferCleanApertureHorizontalOffsetKey: 0,
      kCVImageBufferCleanApertureVerticalOffsetKey: 0,
    ]
    CVBufferSetAttachment(
      buffer, kCVImageBufferCleanApertureKey, aperture as CFDictionary, .shouldPropagate)
    CVPixelBufferLockBaseAddress(buffer, [])
    let start = CVPixelBufferGetBaseAddress(buffer)!
    let stride = CVPixelBufferGetBytesPerRow(buffer)
    memset(start, 0, stride * height)
    for y in Int(rect.minY)..<Int(rect.maxY) {
      let row = (start + stride * y).assumingMemoryBound(to: UInt32.self)
      let content = row.advanced(by: Int(rect.minX))
      content.update(repeating: y < Int(rect.midY) ? 0xffff_ffff : 0xffff_0000, count: contentWidth)
      content.advanced(by: index * 4).update(repeating: 0xff00_0000, count: 4)
    }
    CVPixelBufferUnlockBaseAddress(buffer, [])
    let surface = CVPixelBufferGetIOSurface(buffer)!.takeUnretainedValue()
    let descriptor = MTLTextureDescriptor.texture2DDescriptor(
      pixelFormat: .bgra8Unorm, width: width, height: height, mipmapped: false)
    descriptor.storageMode = .shared
    let texture = device.makeTexture(descriptor: descriptor, iosurface: surface, plane: 0)!
    let frame = WindowFrame(
      captureTime: Self.time(index), texture: texture, validRect: rect, pixelBuffer: buffer,
      slots: slots)
    let first = frame.keep()!
    let second = frame.keep()!
    consumer.consume(frame)
    precondition(first.texture === texture && second.texture === texture)
    precondition(
      CVImageBufferGetCleanRect(buffer) == CGRect(x: 0, y: 0, width: width, height: height))
  }
}

private final class Decoder {
  private let session: VTDecompressionSession

  init(_ sample: WindowEncoder.Sample) {
    precondition(sample.isKeyFrame && sample.format.mediaSubType == .hevc)
    var decoder: VTDecompressionSession?
    let attributes = [
      kCVPixelBufferPixelFormatTypeKey: kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange
    ]
    precondition(
      VTDecompressionSessionCreate(
        allocator: nil, formatDescription: sample.format, decoderSpecification: nil,
        imageBufferAttributes: attributes as CFDictionary, outputCallback: nil,
        decompressionSessionOut: &decoder) == noErr)
    session = decoder!
  }

  func check(_ sample: WindowEncoder.Sample, index: Int) {
    let decoded = OSAllocatedUnfairLock(initialState: false)
    let status = VTDecompressionSessionDecodeFrame(
      session, sampleBuffer: sample.buffer, flags: [], infoFlagsOut: nil
    ) { status, _, image, time, _ in
      precondition(status == noErr && time == Source.time(index))
      let image = image!
      precondition(CVPixelBufferGetWidth(image) == 1920 && CVPixelBufferGetHeight(image) == 1080)
      CVPixelBufferLockBaseAddress(image, .readOnly)
      defer { CVPixelBufferUnlockBaseAddress(image, .readOnly) }
      let start = CVPixelBufferGetBaseAddressOfPlane(image, 0)!
      let stride = CVPixelBufferGetBytesPerRowOfPlane(image, 0)
      func luma(_ x: Int, _ y: Int) -> UInt8 {
        start.load(fromByteOffset: y * stride + x, as: UInt8.self)
      }
      precondition(luma(1440, 200) > 220 && (55...71).contains(luma(1440, 900)))
      let stripe = 4 * index + 2
      if index >= 16 {
        precondition(luma(stripe, 200) < 35)
      } else if index < 12 {
        precondition(luma(64, 200) < 26 && luma(420 + stripe * 1080 / 128, 200) < 35)
      } else {
        precondition(luma(1440, 24) < 26 && luma(stripe * 1920 / 256, 200) < 35)
      }
      decoded.withLock { $0 = true }
    }
    precondition(status == noErr && decoded.withLock { $0 })
  }

  deinit { VTDecompressionSessionInvalidate(session) }
}

extension WindowEncoder {
  fileprivate func disableMetal() {
    session.withLockUnchecked { $0?.converter = nil }
  }

  fileprivate var pool: CVPixelBufferPool? { session.withLockUnchecked { $0?.pool } }
}

@main struct Main {
  private static func checkPlanes(_ device: any MTLDevice) throws {
    guard device.supportsFamily(.apple4) else { return }
    let width = 256
    let height = 16
    let descriptor = MTLTextureDescriptor.texture2DDescriptor(
      pixelFormat: .bgra8Unorm, width: width, height: height, mipmapped: false)
    descriptor.storageMode = .shared
    let texture = device.makeTexture(descriptor: descriptor)!
    var pixels = [UInt32]()
    for y in 0..<height {
      for x in 0..<width {
        let ramp = UInt32(x)
        switch y / 4 {
        case 0: pixels.append(0xff00_0000 | ramp << 16)
        case 1: pixels.append(0xff00_0000 | ramp)
        case 2: pixels.append(ramp << 24 | ramp << 8)
        default: pixels.append((x + y).isMultiple(of: 2) ? 0xffff_00ff : 0xff00_ff00)
        }
      }
    }
    texture.replace(
      region: MTLRegionMake2D(0, 0, width, height), mipmapLevel: 0,
      withBytes: pixels, bytesPerRow: width * 4)
    func buffer(shared: Bool) -> CVPixelBuffer {
      var image: CVPixelBuffer?
      let attributes = [kCVPixelBufferIOSurfacePropertiesKey: [:] as NSDictionary]
      precondition(
        CVPixelBufferCreate(
          nil, width, height,
          kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange,
          shared ? attributes as CFDictionary : nil, &image) == noErr)
      return image!
    }
    let actual = buffer(shared: true)
    let expected = buffer(shared: true)
    let bounds = CGRect(x: 0, y: 0, width: width, height: height)
    let converter = FullFrameConverter(device)!
    precondition(!converter.render(texture, into: buffer(shared: false)))
    precondition(converter.render(texture, into: actual))
    let image = CIImage(mtlTexture: texture)!.oriented(.downMirrored)
    let destination = CIRenderDestination(pixelBuffer: expected)
    destination.colorSpace = CGColorSpace(name: CGColorSpace.itur_709)
    let context = CIContext(options: [.workingColorSpace: NSNull()])
    try context.startTask(
      toRender: image.composited(over: CIImage(color: .black)),
      from: bounds, to: destination, at: .zero
    ).waitUntilCompleted()
    for buffer in [actual, expected] { CVPixelBufferLockBaseAddress(buffer, .readOnly) }
    defer {
      for buffer in [actual, expected] { CVPixelBufferUnlockBaseAddress(buffer, .readOnly) }
    }
    for plane in 0...1 {
      for y in 0..<CVPixelBufferGetHeightOfPlane(actual, plane) {
        func row(_ buffer: CVPixelBuffer) -> UnsafeMutablePointer<UInt8> {
          let base = CVPixelBufferGetBaseAddressOfPlane(buffer, plane)!
          return (base + y * CVPixelBufferGetBytesPerRowOfPlane(buffer, plane))
            .assumingMemoryBound(to: UInt8.self)
        }
        let a = row(actual)
        let b = row(expected)
        for x in 0..<width {
          precondition(
            abs(Int(a[x]) - Int(b[x])) <= 1, "plane \(plane) \(x),\(y): \(a[x]) vs \(b[x])")
        }
      }
    }
  }

  private static func checkBackpressure(_ source: Source) async throws {
    let resume = DispatchSemaphore(value: 0)
    let times = OSAllocatedUnfairLock(initialState: [CMTime]())
    let encoder = try WindowEncoder { sample in
      let time = sample.time
      if time == Source.time(0) {
        precondition(resume.wait(timeout: .now() + 5) == .success)
      }
      times.withLock { $0.append(time) }
    }
    for index in 0...8 { source.send(index, to: encoder) }
    precondition(encoder.dropped == 1)
    resume.signal()
    try await encoder.stop()
    precondition(times.withLock { $0 } == (0..<8).map(Source.time))
  }

  static func main() async throws {
    DispatchQueue.global().asyncAfter(deadline: .now() + 15) { fatalError("encoder timed out") }
    let source = Source(device: MTLCreateSystemDefaultDevice()!)
    try checkPlanes(source.device)
    try await checkBackpressure(source)
    let samples = OSAllocatedUnfairLock(uncheckedState: [WindowEncoder.Sample]())
    let ready = DispatchSemaphore(value: 0)
    let encoder = try WindowEncoder { sample in
      samples.withLockUnchecked { $0.append(sample) }
      ready.signal()
    }
    weak var pool: CVPixelBufferPool?
    pool = encoder.pool
    var image: CVPixelBuffer?
    precondition(CVPixelBufferPoolCreatePixelBuffer(nil, pool!, &image) == noErr)
    weak var pooledImage: CVPixelBuffer?
    pooledImage = image
    precondition(
      CVPixelBufferGetPixelFormatType(image!) == kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange)
    image = nil
    var decoder: Decoder?
    for index in 0..<24 {
      if index == 6 { encoder.requestKeyFrame() }
      if index == 18 { encoder.disableMetal() }
      source.send(index, to: encoder)
      if index < 4 { continue }
      precondition(ready.wait(timeout: .now() + 5) == .success)
      let received = index - 4
      let sample = samples.withLockUnchecked { $0[received] }
      precondition(sample.time == Source.time(received) && sample.dropped == 0)
      if received == 6 { decoder = Decoder(sample) }
      decoder?.check(sample, index: received)
    }
    precondition(decoder != nil && encoder.dropped == 0 && encoder.lastError == nil)
    encoder.requestKeyFrame()
    source.send(23, to: encoder)
    precondition(encoder.dropped == 1)
    let worker = DispatchQueue(label: "window-capture.test")
    worker.async { source.send(24, to: encoder) }
    try await encoder.stop(after: worker)
    precondition(pool == nil && pooledImage == nil)
    source.send(25, to: encoder)
    try await encoder.stop()
    let all = samples.withLockUnchecked { $0 }
    precondition(all.count == 25 && all.last?.time == Source.time(24))
    precondition(all.last?.isKeyFrame == true && all.last?.dropped == 1 && encoder.dropped == 1)
    precondition(all[0].isKeyFrame && all.contains { !$0.isKeyFrame })
  }
}
