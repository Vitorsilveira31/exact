import CoreImage
import CoreMedia
import CoreVideo
import Foundation
import Metal
import VideoToolbox
import os

final class WindowEncoder: WindowFrameConsumer {
  struct Sample {
    let buffer: CMSampleBuffer
    let format: CMVideoFormatDescription
    let dropped: Int
    var time: CMTime { buffer.presentationTimeStamp }
    var isKeyFrame: Bool { buffer.sampleAttachments.first?[.notSync] as? Bool != true }
  }

  struct Failure: Error {
    let status: OSStatus
  }

  private struct Progress {
    // A reset can discard a pending callback. A semaphore would trap on release.
    var inFlight = 0
    var force = false
    var dropped = 0
    var lastError: OSStatus?

    mutating func begin(_ time: CMTime, after lastTime: CMTime) -> Bool? {
      guard time.isNumeric, time > lastTime, inFlight < 8 else {
        dropped += 1
        return nil
      }
      inFlight += 1
      defer { force = false }
      return force
    }

    mutating func drop(_ status: OSStatus, retryKeyFrame: Bool) {
      inFlight -= 1
      dropped += 1
      if status != noErr { lastError = status }
      if retryKeyFrame { force = true }
    }
  }

  private let progress = OSAllocatedUnfairLock(initialState: Progress())
  private let session: OSAllocatedUnfairLock<Session?>
  private let delivery = DispatchQueue(label: "window-capture.samples")

  init(output: @escaping @Sendable (Sample) -> Void) throws {
    session = OSAllocatedUnfairLock(uncheckedState: try Session(output: output))
  }

  var dropped: Int { progress.withLock { $0.dropped } }
  var lastError: OSStatus? { progress.withLock { $0.lastError } }

  func requestKeyFrame() {
    progress.withLock { $0.force = true }
  }

  func consume(_ frame: borrowing WindowFrame) {
    session.withLockUnchecked { current in
      guard let current else { return }
      let time = frame.captureTime
      let lastTime = current.lastTime
      let force = progress.withLock { $0.begin(time, after: lastTime) }
      guard let force else { return }
      do {
        let image = try autoreleasepool { try current.convert(frame) }
        let properties = force ? [kVTEncodeFrameOptionKey_ForceKeyFrame: true] as CFDictionary : nil
        try Self.check(
          VTCompressionSessionEncodeFrame(
            current.encoder, imageBuffer: image, presentationTimeStamp: time, duration: .invalid,
            frameProperties: properties, infoFlagsOut: nil
          ) {
            [progress, delivery, output = current.output] status, flags, buffer in
            guard status == noErr, !flags.contains(.frameDropped), let buffer,
              let format = buffer.formatDescription
            else {
              progress.withLock { $0.drop(status, retryKeyFrame: force) }
              return
            }
            // VideoToolbox can call back before EncodeFrame returns. Hand the sample to
            // one serial reader so the app never holds up the borrowed capture frame.
            nonisolated(unsafe) let sample = Sample(
              buffer: buffer, format: format, dropped: progress.withLock { $0.dropped })
            delivery.async {
              output(sample)
              progress.withLock { $0.inFlight -= 1 }
            }
          })
        current.lastTime = time
      } catch {
        let status = (error as? Failure)?.status ?? kCVReturnError
        progress.withLock { $0.drop(status, retryKeyFrame: force) }
      }
    }
  }

  func stop(after worker: DispatchQueue = .global()) async throws {
    let result = await withCheckedContinuation { done in
      worker.async { [session, delivery] in
        let status = session.withLockUnchecked { current -> OSStatus in
          defer { current = nil }
          guard let current else { return noErr }
          return VTCompressionSessionCompleteFrames(
            current.encoder, untilPresentationTimeStamp: .invalid)
        }
        delivery.async { done.resume(returning: status) }
      }
    }
    try Self.check(result)
  }

  private static func check(_ status: OSStatus) throws {
    guard status == noErr else { throw Failure(status: status) }
  }

  private final class Session {
    let encoder: VTCompressionSession
    lazy var converter = MTLCreateSystemDefaultDevice().flatMap(FullFrameConverter.init)
    lazy var context = CIContext(options: [
      .workingColorSpace: NSNull(), .cacheIntermediates: false,
    ])
    let pool: CVPixelBufferPool
    let output: @Sendable (Sample) -> Void
    var lastTime = CMTime.negativeInfinity

    init(output: @escaping @Sendable (Sample) -> Void) throws {
      self.output = output
      let hardware = [kVTVideoEncoderSpecification_RequireHardwareAcceleratedVideoEncoder: true]
      let attributes =
        [
          kCVPixelBufferPixelFormatTypeKey: kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange,
          kCVPixelBufferIOSurfacePropertiesKey: [:] as NSDictionary,
        ] as CFDictionary
      var created: VTCompressionSession?
      try check(
        VTCompressionSessionCreate(
          allocator: nil, width: 1920, height: 1080, codecType: kCMVideoCodecType_HEVC,
          encoderSpecification: hardware as CFDictionary, imageBufferAttributes: attributes,
          compressedDataAllocator: nil, outputCallback: nil, refcon: nil,
          compressionSessionOut: &created))
      guard let created else { throw Failure(status: kVTCouldNotFindVideoEncoderErr) }
      encoder = created
      let options: [CFString: Any] = [
        kVTCompressionPropertyKey_RealTime: true,
        kVTCompressionPropertyKey_AllowFrameReordering: false,
        kVTCompressionPropertyKey_AllowOpenGOP: false,
        kVTCompressionPropertyKey_ExpectedFrameRate: 60,
        kVTCompressionPropertyKey_AverageBitRate: 12_000_000,
        kVTCompressionPropertyKey_ColorPrimaries: kCVImageBufferColorPrimaries_ITU_R_709_2,
        kVTCompressionPropertyKey_TransferFunction: kCVImageBufferTransferFunction_ITU_R_709_2,
        kVTCompressionPropertyKey_YCbCrMatrix: kCVImageBufferYCbCrMatrix_ITU_R_709_2,
      ]
      try check(VTSessionSetProperties(created, propertyDictionary: options as CFDictionary))
      try check(VTCompressionSessionPrepareToEncodeFrames(created))
      var usingHardware: Unmanaged<CFBoolean>?
      try check(
        VTSessionCopyProperty(
          created, key: kVTCompressionPropertyKey_UsingHardwareAcceleratedVideoEncoder,
          allocator: nil, valueOut: &usingHardware))
      guard let usingHardware, CFBooleanGetValue(usingHardware.takeRetainedValue()) else {
        throw Failure(status: kVTCouldNotFindVideoEncoderErr)
      }
      guard let pool = VTCompressionSessionGetPixelBufferPool(created) else {
        throw Failure(status: kCVReturnInvalidPoolAttributes)
      }
      self.pool = pool
    }

    func convert(_ frame: borrowing WindowFrame) throws -> CVPixelBuffer {
      let rect = frame.validRect
      guard !rect.isEmpty else {
        throw Failure(status: kCVReturnInvalidArgument)
      }
      var image: CVPixelBuffer?
      try check(CVPixelBufferPoolCreatePixelBuffer(nil, pool, &image))
      guard let image else { throw Failure(status: kCVReturnAllocationFailed) }
      let width = CGFloat(CVPixelBufferGetWidth(image))
      let height = CGFloat(CVPixelBufferGetHeight(image))
      let texture = frame.texture
      if texture.pixelFormat == .bgra8Unorm,
        texture.width == Int(width), texture.height == Int(height),
        rect == CGRect(x: 0, y: 0, width: width, height: height),
        converter?.render(texture, into: image) == true
      {
        return image
      }
      guard let source = CIImage(mtlTexture: texture) else {
        throw Failure(status: kCVReturnInvalidArgument)
      }
      let scale = min(width / rect.width, height / rect.height)
      // Metal row zero maps to Core Image y = 0. Crop in texture coordinates before flipping.
      let fit = CGAffineTransform(translationX: width / 2, y: height / 2)
        .scaledBy(x: scale, y: -scale)
        .translatedBy(x: -rect.midX, y: -rect.midY)
      let fitted = source.cropped(to: rect).clampedToExtent().transformed(by: fit)
        .cropped(to: rect.applying(fit))
      let destination = CIRenderDestination(pixelBuffer: image)
      destination.colorSpace = CGColorSpace(name: CGColorSpace.itur_709)
      let task = try context.startTask(
        toRender: fitted.composited(over: CIImage(color: .black)),
        from: CGRect(x: 0, y: 0, width: width, height: height),
        to: destination, at: .zero)
      try task.waitUntilCompleted()
      return image
    }

    deinit {
      VTCompressionSessionInvalidate(encoder)
    }
  }
}

// Each chroma sample shares the four premultiplied RGB values composited over black.
private struct FullFrameConverter {
  private let queue: any MTLCommandQueue
  private let pipeline: any MTLComputePipelineState

  init?(_ device: any MTLDevice) {
    let source = """
      #include <metal_stdlib>
      using namespace metal;

      kernel void convert(texture2d<float, access::read> input [[texture(0)]],
                          texture2d<float, access::write> luma [[texture(1)]],
                          texture2d<float, access::write> chroma [[texture(2)]],
                          uint2 block [[thread_position_in_grid]]) {
        constexpr float3 weights(0.2126, 0.7152, 0.0722);
        float3 sum = 0;
        for (uint i = 0; i < 4; ++i) {
          uint2 p = block * 2 + uint2(i % 2, i / 2);
          float3 rgb = input.read(p).rgb;
          sum += rgb;
          luma.write(float4((16 + 219 * dot(rgb, weights)) / 255), p);
        }
        float3 mean = sum * 0.25;
        float2 uv = (mean.br - dot(mean, weights)) / (2 * (1 - weights.br));
        chroma.write(float4((128 + 224 * uv) / 255, 0, 1), block);
      }
      """
    guard device.supportsFamily(.apple4),
      let queue = device.makeCommandQueue(),
      let library = try? device.makeLibrary(source: source, options: nil),
      let function = library.makeFunction(name: "convert"),
      let pipeline = try? device.makeComputePipelineState(function: function)
    else { return nil }
    self.queue = queue
    self.pipeline = pipeline
  }

  func render(_ texture: any MTLTexture, into image: CVPixelBuffer) -> Bool {
    guard texture.device === queue.device,
      let surface = CVPixelBufferGetIOSurface(image)?.takeUnretainedValue()
    else { return false }
    func plane(_ index: Int, _ format: MTLPixelFormat) -> (any MTLTexture)? {
      let descriptor = MTLTextureDescriptor.texture2DDescriptor(
        pixelFormat: format, width: CVPixelBufferGetWidthOfPlane(image, index),
        height: CVPixelBufferGetHeightOfPlane(image, index), mipmapped: false)
      descriptor.storageMode = .shared
      descriptor.usage = .shaderWrite
      return queue.device.makeTexture(descriptor: descriptor, iosurface: surface, plane: index)
    }
    guard let y = plane(0, .r8Unorm), let uv = plane(1, .rg8Unorm),
      let command = queue.makeCommandBuffer(), let pass = command.makeComputeCommandEncoder()
    else { return false }
    pass.setComputePipelineState(pipeline)
    pass.setTexture(texture, index: 0)
    pass.setTexture(y, index: 1)
    pass.setTexture(uv, index: 2)
    pass.dispatchThreads(
      MTLSize(width: uv.width, height: uv.height, depth: 1),
      threadsPerThreadgroup: MTLSize(width: pipeline.threadExecutionWidth, height: 4, depth: 1))
    pass.endEncoding()
    command.commit()
    command.waitUntilCompleted()
    return command.status == .completed
  }
}
