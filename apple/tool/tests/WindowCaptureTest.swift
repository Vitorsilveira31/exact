import Foundation
import Metal
import ScreenCaptureKit

@MainActor class ExactModule {
  func destroy() {}
}
struct CallContext {}
struct WindowCaptureState: Sendable {
  let state, reason: String
  let skipped: Double
}

private protocol SCContentSharingPickerObserver {}
private protocol SCStreamDelegate {}
private protocol SCStreamOutput: AnyObject, Sendable {
  func stream(
    _ stream: SCStream, didOutputSampleBuffer sample: CMSampleBuffer, of type: SCStreamOutputType
  )
}

@MainActor private final class SCContentSharingPicker {
  static let shared = SCContentSharingPicker()
  var defaultConfiguration = SCContentSharingPickerConfiguration()
  var isActive = false
  weak var observer: WindowSession?
  let stops = AsyncStream<Void>.makeStream()

  func add(_ session: WindowSession) {
    precondition(observer == nil)
    observer = session
  }
  func remove(_ session: WindowSession) {
    precondition(observer === session)
    observer = nil
    stops.continuation.yield(())
  }
  func present(using style: SCShareableContentStyle) {
    precondition(isActive && style == .window)
    precondition(defaultConfiguration.allowedPickerModes == .singleWindow)
    precondition(!defaultConfiguration.allowsChangingSelectedContent)
  }
}

struct SCContentFilter: Sendable {
  enum Audio { case off, on, missingOwner, refused, failedStart }
  struct Window { let owningApplication: Int? }
  var style = SCShareableContentStyle.window
  var audio = Audio.off
  var includedWindows: [Window] { [Window(owningApplication: audio == .missingOwner ? nil : 1)] }
  let pointPixelScale: Float = 2
  let contentRect = CGRect(x: 0, y: 0, width: 960, height: 540)
}

@MainActor final class SCStream {
  static let starts = AsyncStream<SCStream>.makeStream()
  let sizes = AsyncStream<CGSize>.makeStream()
  private var resize: CheckedContinuation<Void, Error>?
  private var frames: WindowFrames!
  private let audio: SCContentFilter.Audio
  private var sound: (any SCStreamOutput)?
  private var soundQueue: DispatchQueue?
  weak var lastImage: CVPixelBuffer?
  var stopped = false

  @available(macOS 15.2, *)
  fileprivate init(
    filter: SCContentFilter, configuration: SCStreamConfiguration, delegate: WindowSession
  ) {
    audio = filter.audio
    precondition(filter.style == .window && !configuration.includeChildWindows)
    precondition(configuration.capturesAudio == (audio != .off) && !configuration.captureMicrophone)
    precondition(!configuration.excludesCurrentProcessAudio)
    precondition(configuration.width == 1920 && configuration.height == 1080)
    precondition(configuration.minimumFrameInterval == .zero)
  }
  fileprivate func addStreamOutput(
    _ output: any SCStreamOutput, type: SCStreamOutputType, sampleHandlerQueue: DispatchQueue
  ) throws {
    if type == .screen {
      frames = output as? WindowFrames
      precondition(sampleHandlerQueue === frames.input)
    } else {
      precondition(type == .audio && audio != .off && sound == nil)
      precondition(sampleHandlerQueue !== frames.input && sampleHandlerQueue !== frames.output)
      if audio == .refused { throw CancellationError() }
      sound = output
      soundQueue = sampleHandlerQueue
    }
  }
  func startCapture() async throws {
    precondition(audio != .missingOwner && (sound == nil) == (audio == .off))
    if audio == .failedStart {
      throw NSError(
        domain: SCStreamErrorDomain, code: SCStreamError.failedToStartAudioCapture.rawValue)
    }
    Self.starts.continuation.yield(self)
  }
  @available(macOS 15.2, *)
  func updateConfiguration(_ options: SCStreamConfiguration) async throws {
    precondition(!stopped && resize == nil)
    precondition(options.minimumFrameInterval == .zero && options.queueDepth == 5)
    precondition(options.capturesAudio == (audio != .off) && !options.includeChildWindows)
    precondition(!options.captureMicrophone && !options.excludesCurrentProcessAudio)
    try await withCheckedThrowingContinuation {
      resize = $0
      sizes.continuation.yield(CGSize(width: options.width, height: options.height))
    }
  }
  func finishResize(_ result: Result<Void, Error> = .success(())) {
    let pending = resize!
    resize = nil
    pending.resume(with: result)
  }
  func stopCapture() async throws { stopped = true }
  func stopCapture(completionHandler: (Error?) -> Void) {
    stopped = true
    completionHandler(nil)
  }
  func send(
    _ number: Int64, _ status: SCFrameStatus = .complete,
    size: CGSize = CGSize(width: 1920, height: 1080),
    rect: CGRect = CGRect(x: 1, y: 2, width: 959, height: 539), contentScale: CGFloat? = nil
  ) throws {
    var image: CVPixelBuffer?
    let attributes =
      [
        kCVPixelBufferIOSurfacePropertiesKey: [:] as NSDictionary,
        kCVPixelBufferMetalCompatibilityKey: true,
      ] as CFDictionary
    precondition(
      CVPixelBufferCreate(
        nil, Int(size.width), Int(size.height), kCVPixelFormatType_32BGRA, attributes, &image) == 0)
    let buffer = image!
    lastImage = buffer
    CVPixelBufferLockBaseAddress(buffer, [])
    CVPixelBufferGetBaseAddress(buffer)!.storeBytes(of: UInt32(number), as: UInt32.self)
    CVPixelBufferUnlockBaseAddress(buffer, [])
    let timing = CMSampleTimingInfo(
      duration: .invalid, presentationTimeStamp: CMTime(value: number, timescale: 60),
      decodeTimeStamp: .invalid)
    let sample = try CMSampleBuffer(
      imageBuffer: buffer, formatDescription: CMVideoFormatDescription(imageBuffer: buffer),
      sampleTiming: timing)
    let info =
      (CMSampleBufferGetSampleAttachmentsArray(sample, createIfNecessary: true)
      as! [NSMutableDictionary])[0]
    info[SCStreamFrameInfo.status] = status.rawValue
    info[SCStreamFrameInfo.contentRect] = rect.dictionaryRepresentation
    info[SCStreamFrameInfo.contentScale] = contentScale
    info[SCStreamFrameInfo.scaleFactor] = 2.0
    frames.stream(self, didOutputSampleBuffer: sample, of: .screen)
  }
  func drain() { frames.output.sync {} }
}

private func number(_ texture: any MTLTexture) -> Int64 {
  var pixel: UInt32 = 0
  texture.getBytes(&pixel, bytesPerRow: 4, from: MTLRegionMake2D(0, 0, 1, 1), mipmapLevel: 0)
  return Int64(pixel)
}

private final class Keeper: WindowFrameConsumer {
  let received = AsyncStream<KeptWindowFrame?>.makeStream()

  func consume(_ frame: borrowing WindowFrame) {
    let kept = frame.keep()
    if let kept {
      precondition(kept.texture === frame.texture && kept.captureTime == frame.captureTime)
      precondition(kept.validRect == frame.validRect && kept.pixelFormat == frame.pixelFormat)
    }
    received.continuation.yield(kept)
  }
}

private final class Probe: WindowFrameConsumer {
  let received = AsyncStream<Int64>.makeStream()
  let resume = DispatchSemaphore(value: 0)

  func consume(_ frame: borrowing WindowFrame) {
    dispatchPrecondition(condition: .notOnQueue(.main))
    precondition(frame.pixelFormat == kCVPixelFormatType_32BGRA)
    precondition(frame.validRect == CGRect(x: 2, y: 4, width: 1918, height: 1076))
    precondition(frame.texture.width == 1920 && frame.texture.height == 1080)
    let pixel = number(frame.texture)
    precondition(frame.captureTime == CMTime(value: pixel, timescale: 60))
    _ = Unmanaged.passRetained(frame.keep()!).autorelease()
    received.continuation.yield(pixel)
    precondition(resume.wait(timeout: .now() + 5) == .success)
  }
}

@main struct Main {
  @MainActor static func main() async throws {
    guard #available(macOS 15.2, *) else { return }
    DispatchQueue.global().asyncAfter(deadline: .now() + 15) { fatalError("capture timed out") }
    let picker = SCContentSharingPicker.shared
    picker.defaultConfiguration.allowsChangingSelectedContent = true
    let module = WindowCaptureModule()
    let probe = Probe()
    module.consumer = probe
    var received = probe.received.stream.makeAsyncIterator()
    var starts = SCStream.starts.stream.makeAsyncIterator()
    var stops = picker.stops.stream.makeAsyncIterator()
    func open() -> AsyncStream<WindowCaptureState> { module.windowCapture(context: CallContext()) }

    var cancelled = open().makeAsyncIterator()
    let choosing = await cancelled.next()
    precondition(choosing?.state == "choosing")
    let old = picker.observer!
    var busy = WindowCaptureModule().windowCapture(context: CallContext()).makeAsyncIterator()
    let rejected = await busy.next()
    precondition(rejected?.reason == "busy" && picker.observer === old)
    old.contentSharingPicker(picker, didCancelFor: nil)
    let end = await cancelled.next()
    precondition(end?.reason == "cancelled")
    _ = await stops.next()
    precondition(!picker.isActive && picker.defaultConfiguration.allowsChangingSelectedContent)

    let waiting = open()
    let dismissed = picker.observer!
    let leave = Task { for await _ in waiting {} }
    leave.cancel()
    await leave.value
    _ = await stops.next()
    precondition(!picker.isActive)

    var invalid = open().makeAsyncIterator()
    picker.observer!.contentSharingPicker(picker, didUpdateWith: .init(style: .display), for: nil)
    _ = await stops.next()
    let refused = await invalid.next()
    precondition(refused?.reason == "invalid-selection")

    var states = open().makeAsyncIterator()
    let selected = picker.observer!
    dismissed.contentSharingPicker(picker, didUpdateWith: .init(), for: nil)
    selected.contentSharingPicker(picker, didUpdateWith: .init(), for: nil)
    let source = await starts.next()!
    var second = open().makeAsyncIterator()
    let inUse = await second.next()
    precondition(inUse?.reason == "busy" && picker.observer === selected)
    try source.send(0, .suspended)
    let paused = await states.next()
    precondition(paused?.state == "paused" && paused?.skipped == 0)
    try source.send(1)
    let first = await received.next()
    precondition(first == 1)
    let firstReleased = { [weak image = source.lastImage] in image == nil }
    try source.send(2)
    try source.send(3)
    try source.send(4, .idle)
    try source.send(5)
    let running = await states.next()
    precondition(running?.state == "running" && running?.skipped == 2)
    probe.resume.signal()
    let newest = await received.next()
    precondition(newest == 5 && firstReleased())
    let stillBorrowed = { [weak image = source.lastImage] in image != nil }
    try source.send(6)
    try source.send(0, .blank)
    try source.send(0, .blank)
    let blank = await states.next()
    precondition(blank?.state == "paused" && blank?.skipped == 3)
    try source.send(7)
    try source.send(0, .suspended)
    let suspended = await states.next()
    precondition(suspended?.state == "paused" && suspended?.skipped == 4)
    try source.send(8)
    precondition(stillBorrowed() && source.lastImage != nil)
    selected.streamDidBecomeInactive(source)
    _ = await stops.next()
    let closed = await states.next()
    precondition(closed?.reason == "window-closed" && closed?.skipped == 4)
    let finished = await states.next()
    precondition(finished == nil && source.stopped && source.lastImage == nil)
    probe.resume.signal()
    try source.send(9)
    source.drain()
    precondition(!stillBorrowed())

    for (code, reason) in [
      (SCStreamError.noCaptureSource, "window-closed"), (.userStopped, "stopped"),
    ] {
      var closing = open().makeAsyncIterator()
      let delegate = picker.observer!
      delegate.contentSharingPicker(picker, didUpdateWith: .init(), for: nil)
      let gone = await starts.next()!
      try gone.send(0, .suspended)
      try gone.send(0, .stopped)
      try gone.send(9)
      gone.drain()
      let error = NSError(domain: SCStreamErrorDomain, code: code.rawValue)
      delegate.stream(gone, didStopWithError: error)
      _ = await stops.next()
      let terminal = await closing.next()
      precondition(terminal?.reason == reason)
    }

    let live = open()
    picker.observer!.contentSharingPicker(picker, didUpdateWith: .init(), for: nil)
    let last = await starts.next()!
    let page = Task { for await _ in live {} }
    page.cancel()
    await page.value
    _ = await stops.next()
    precondition(last.stopped && !picker.isActive)
    try last.send(8)
    last.drain()
    probe.received.continuation.finish()
    let late = await received.next()
    precondition(late == nil)

    let keeper = Keeper()
    module.consumer = keeper
    var kept = keeper.received.stream.makeAsyncIterator()
    var session = open().makeAsyncIterator()
    picker.observer!.contentSharingPicker(picker, didUpdateWith: .init(), for: nil)
    let stream = await starts.next()!
    var sizes = stream.sizes.stream.makeAsyncIterator()
    let full = CGRect(x: 0, y: 0, width: 960, height: 540)
    let large = CGSize(width: 2560, height: 1440)
    try stream.send(10, rect: full, contentScale: 0.75)
    var held = await kept.next()!
    stream.drain()
    let alive = { [weak image = stream.lastImage] in image != nil }
    precondition(held!.pixelBuffer === stream.lastImage)
    let grown = await sizes.next()
    precondition(grown == large)
    stream.finishResize()
    try stream.send(
      11, size: large, rect: CGRect(x: 0, y: 0, width: 1280, height: 720), contentScale: 1)
    let other = await kept.next()!
    precondition(held!.texture.width == 1920 && other!.texture.width == 2560)
    precondition(other!.validRect.size == large)
    try stream.send(
      12, size: large, rect: CGRect(x: 0, y: 0, width: 640, height: 480), contentScale: 1)
    let refusedKeep = await kept.next()!
    stream.drain()
    precondition(refusedKeep == nil && stream.lastImage == nil)
    let shrunk = await sizes.next()
    precondition(shrunk == CGSize(width: 1280, height: 960))
    precondition(alive() && number(held!.texture) == 10)
    held = nil
    precondition(!alive())
    try stream.send(13, rect: full, contentScale: 0.75)
    let reused = await kept.next()!
    try stream.send(14, rect: full, contentScale: 1)
    _ = await kept.next()
    stream.finishResize()
    let latest = await sizes.next()
    precondition(latest == CGSize(width: 1920, height: 1080))
    module.destroy()
    stream.finishResize(.failure(CancellationError()))
    let stopped = await session.next()
    precondition(stopped?.reason == "stopped" && stopped?.skipped == 0)

    var next = open().makeAsyncIterator()
    picker.observer!.contentSharingPicker(picker, didUpdateWith: .init(), for: nil)
    let restarted = await starts.next()!
    var changes = restarted.sizes.stream.makeAsyncIterator()
    try restarted.send(15, rect: full, contentScale: 0.75)
    restarted.drain()
    try restarted.send(16, rect: full, contentScale: 0.5)
    let independent = await kept.next()!
    precondition(number(independent!.texture) == 15)
    let lastSize = await changes.next()
    precondition(lastSize == CGSize(width: 3840, height: 2160))
    let active = await next.next()
    precondition(active?.state == "running")
    restarted.finishResize(.failure(CancellationError()))
    let failed = await next.next()
    precondition(failed?.reason == "failed" && restarted.stopped)
    precondition(number(other!.texture) == 11 && number(reused!.texture) == 13)
  }
}
