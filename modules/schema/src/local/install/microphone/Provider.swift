import AVFoundation
import ExactAppModules
import ExactModules
import Foundation

#if os(iOS)
  import UIKit
#else
  import AppKit
#endif

// Each engine owns a separate ring. A late tap can write only into its old ring.
private final class Samples: @unchecked Sendable {
  private let lock = NSLock()
  private let rate: Int
  private var ring: [Float]
  private var written = 0
  private var taken = 0
  private var start = 0
  private var gaps: ArraySlice<(end: Int, ms: Double)> = []
  private var endMs: Double?
  private var next: AVAudioFramePosition?

  init(rate: Int) {
    self.rate = rate
    ring = Array(repeating: 0, count: rate * 2)
  }

  func append(_ buffer: AVAudioPCMBuffer, at time: AVAudioTime) {
    let count = Int(buffer.frameLength)
    guard count > 0, time.isHostTimeValid, let channels = buffer.floatChannelData,
      buffer.format.sampleRate == Double(rate)
    else { return }
    let ms = AVAudioTime.seconds(forHostTime: time.hostTime) * 1000
    lock.lock()
    defer { lock.unlock() }
    if let endMs, abs(endMs - ms) > 2 || (time.isSampleTimeValid && next != time.sampleTime) {
      gaps.append((written, endMs))
    }
    next = time.isSampleTimeValid ? time.sampleTime + Int64(count) : nil
    endMs = ms + Double(count) * 1000 / Double(rate)
    let n = Int(buffer.format.channelCount)
    let interleaved = buffer.format.isInterleaved
    for i in 0..<count {
      var sum: Float = 0
      for c in 0..<n {
        sum += interleaved ? channels[0][i * n + c] : channels[c][i]
      }
      ring[written % ring.count] = min(1, max(-1, sum / Float(n)))
      written += 1
    }
    discardGaps(through: max(taken, written - ring.count))
  }

  // Keep overlap inside the current segment and bound the queue even if every tap skips.
  private func discardGaps(through frame: Int) {
    while let gap = gaps.first, gap.end <= frame {
      start = gaps.removeFirst().end
    }
    if gaps.isEmpty {
      gaps = []
    } else if gaps.startIndex > gaps.count {
      gaps = ArraySlice(Array(gaps))
    }
  }

  func read(_ overlap: Int, state: String) -> (MicrophoneRead, more: Bool) {
    lock.lock()
    defer { lock.unlock() }
    let oldest = max(start, written - ring.count)
    let fresh = max(taken, oldest)
    let from = fresh == written ? fresh : max(oldest, fresh - overlap * rate / 1000)
    let end = gaps.first?.end ?? written
    let clock = gaps.first?.ms ?? endMs
    let count = end - from
    var bytes = [UInt8](repeating: 0, count: count * 4)
    if count > 0 {
      let index = from % ring.count
      let first = min(count, ring.count - index)
      ring.withUnsafeBytes { source in
        bytes.withUnsafeMutableBytes { dest in
          dest.copyMemory(
            from: UnsafeRawBufferPointer(rebasing: source[index * 4..<(index + first) * 4]))
          if first < count {
            dest.baseAddress!.advanced(by: first * 4).copyMemory(
              from: source.baseAddress!, byteCount: (count - first) * 4)
          }
        }
      }
    }
    defer {
      taken = end
      discardGaps(through: taken)
    }
    let block = MicrophoneRead(
      samples: bytes, sampleRate: Int64(rate),
      clockMs: count == 0 ? nil : clock! - Double(count) * 1000 / Double(rate),
      repeated: Int64(fresh - from), missed: Int64(fresh - taken), state: state)
    return (block, end < written)
  }
}

final class MicrophoneModule: ExactModule {
  private var generation = 0
  private var engine: AVAudioEngine?
  private var samples: Samples?
  private var echo = false
  private var observers: [NSObjectProtocol] = []
  private var retry = ContinuousClock.now
  #if os(iOS)
    private var restore: (() -> Void)?
  #endif

  func openMicrophone(context call: CallContext, args: LocalMicrophone_OpenMicrophoneArgs)
    async throws -> String
  {
    destroy()
    let ticket = generation
    let allowed = try await context.request(.microphone, for: call)
    try Task.checkCancellation()
    guard generation == ticket else { throw CancellationError() }
    guard allowed else { return "denied" }
    guard foreground else { return "unavailable" }
    echo = args.echoCancellation
    do {
      try listen()
      return "granted"
    } catch {
      destroy()
      return "unavailable"
    }
  }

  private var foreground: Bool {
    #if os(iOS)
      return UIApplication.shared.applicationState != .background
    #else
      return NSApp?.isActive ?? true
    #endif
  }

  private func listen() throws {
    #if os(iOS)
      let session = AVAudioSession.sharedInstance()
      let category = session.category
      let mode = session.mode
      let options = session.categoryOptions
      let wanted: AVAudioSession.Mode = echo ? .voiceChat : .measurement
      try session.setCategory(
        .playAndRecord, mode: wanted,
        options: echo ? [.defaultToSpeaker, .allowBluetoothHFP] : [.defaultToSpeaker])
      restore = {
        guard session.category == .playAndRecord && session.mode == wanted else { return }
        try? session.setCategory(category, mode: mode, options: options)
      }
      try session.setActive(true)
    #endif
    let audio = AVAudioEngine()
    let input = audio.inputNode
    if echo { try input.setVoiceProcessingEnabled(true) }
    let format = input.outputFormat(forBus: 0)
    guard format.channelCount > 0, (8000...192000).contains(format.sampleRate),
      format.commonFormat == .pcmFormatFloat32
    else {
      throw ModuleCallError.declaredRefusal(reason: "Check the microphone format.")
    }
    let ring = Samples(rate: Int(format.sampleRate))
    input.installTap(onBus: 0, bufferSize: 1024, format: format) { @Sendable buffer, time in
      ring.append(buffer, at: time)
    }
    engine = audio
    try audio.start()
    samples = ring
    observe(.AVAudioEngineConfigurationChange, object: audio)
    #if os(iOS)
      observe(UIApplication.didEnterBackgroundNotification)
      observe(AVAudioSession.routeChangeNotification)
      observe(AVAudioSession.interruptionNotification)
      observe(AVAudioSession.mediaServicesWereResetNotification)
    #else
      observe(NSApplication.didResignActiveNotification)
    #endif
  }

  private func observe(_ name: Notification.Name, object: AnyObject? = nil) {
    let token = NotificationCenter.default.addObserver(forName: name, object: object, queue: nil) {
      [weak self, weak engine] notification in
      #if os(iOS)
        if name == AVAudioSession.interruptionNotification,
          notification.userInfo?[AVAudioSessionInterruptionTypeKey] as? UInt
            != AVAudioSession.InterruptionType.began.rawValue
        {
          return
        }
        // Setting our own category also posts a route change.
        if name == AVAudioSession.routeChangeNotification,
          notification.userInfo?[AVAudioSessionRouteChangeReasonKey] as? UInt
            == AVAudioSession.RouteChangeReason.categoryChange.rawValue
        {
          return
        }
      #endif
      Task { @MainActor [weak self, weak engine] in
        guard let self, let engine, self.engine === engine else { return }
        self.pause()
      }
    }
    observers.append(token)
  }

  private func pause() {
    for token in observers { NotificationCenter.default.removeObserver(token) }
    observers.removeAll()
    engine?.inputNode.removeTap(onBus: 0)
    engine?.stop()
    engine = nil
    #if os(iOS)
      restore?()
      restore = nil
    #endif
  }

  func readMicrophone(context: CallContext, args: LocalMicrophone_ReadMicrophoneArgs) async throws
    -> MicrophoneRead
  {
    guard (0...1000).contains(args.overlapMs) else {
      throw ModuleCallError.invalidArgument(field: "overlapMs", detail: "Choose 0 to 1000 ms.")
    }
    guard let samples else {
      return MicrophoneRead(
        samples: [], sampleRate: 0, clockMs: nil, repeated: 0, missed: 0, state: "closed")
    }
    if engine != nil && (engine?.isRunning == false || !foreground) { pause() }
    let (result, more) = samples.read(
      Int(args.overlapMs), state: engine == nil ? "paused" : "listening")
    if !more && engine == nil && ContinuousClock.now >= retry {
      guard foreground else { return result }
      retry = ContinuousClock.now + .seconds(1)
      do { try listen() } catch { pause() }
    }
    return result
  }

  func closeMicrophone(context: CallContext, args: LocalMicrophone_CloseMicrophoneArgs) async throws
  {
    destroy()
  }

  override func destroy() {
    generation += 1
    pause()
    samples = nil
    retry = .now
  }
}
