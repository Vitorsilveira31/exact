import AVFoundation

@MainActor class ExactModule {
  let context = Permission()
  func destroy() {}
}
struct TransportPosition { let take: Double, timeMs: Double, startClockMs: Double? }
struct CallContext {}
struct LocalAudio_TransportTimeArgs {}
struct LocalAudio_StopTransportArgs {}
enum ModuleCallError: Error {
  case invalidArgument(field: String, detail: String)
  case declaredRefusal(reason: String)
}
struct SoundCue {
  var sample: Int64 = 0
  let atMs: Double
  let gain: Double
}
struct LocalAudio_ScheduleSoundsArgs {
  let durationMs: Int64 = 100
  let cues: [SoundCue]
  let gate: DispatchSemaphore?
  var samples: [String] {
    if let gate {
      precondition(gate.wait(timeout: .now() + 10) == .success)
      gate.signal()
    }
    return ["AEAAwA==", "yTI="]
  }
}

struct LocalMicrophone_OpenMicrophoneArgs { let echoCancellation: Bool }
struct LocalMicrophone_CloseMicrophoneArgs {}
struct LocalMicrophone_ReadMicrophoneArgs { let overlapMs: Int64 }
struct MicrophoneRead {
  let samples: [UInt8]
  let sampleRate: Int64
  let clockMs: Double?
  let repeated, missed: Int64
  let state: String
}

@MainActor final class Permission {
  enum Grant { case microphone }
  var allowed = false
  func request(_: Grant, for _: CallContext) async throws -> Bool {
    await Task.yield()
    return allowed
  }
}

#if os(iOS)
  enum UIApplication {
    static let didEnterBackgroundNotification = Notification.Name("background")
    static let shared = UIApplicationState()
    struct UIApplicationState {
      enum State { case active, background }
      let applicationState = State.active
    }
  }
  let AVAudioSessionRouteChangeReasonKey = "route"
  let AVAudioSessionInterruptionTypeKey = "interruption"
  final class AVAudioSession {
    enum Category { case playback, playAndRecord }
    enum Mode { case moviePlayback, voiceChat, measurement }
    enum Option: Hashable { case defaultToSpeaker, allowBluetoothHFP, mixWithOthers }
    enum RouteChangeReason: UInt { case categoryChange, newDeviceAvailable }
    enum InterruptionType: UInt { case ended, began }
    static let routeChangeNotification = Notification.Name("route")
    static let interruptionNotification = Notification.Name("interruption")
    static let mediaServicesWereResetNotification = Notification.Name("reset")
    @MainActor static let session = AVAudioSession()
    @MainActor static func sharedInstance() -> AVAudioSession { session }
    let outputLatency = 0.02
    var category = Category.playback
    var mode = Mode.moviePlayback
    var categoryOptions: Set<Option> = [.mixWithOthers]
    func setCategory(_ value: Category, mode: Mode, options: Set<Option>) throws {
      category = value
      self.mode = mode
      categoryOptions = options
    }
    func setActive(_ active: Bool) throws { precondition(active) }
    func checkRestored() {
      precondition(
        category == .playback && mode == .moviePlayback && categoryOptions == [.mixWithOthers])
    }
  }
#endif

@MainActor final class Input {
  var voice = false
  let format = AVAudioFormat(standardFormatWithSampleRate: 48000, channels: 2)!
  var tap: AVAudioNodeTapBlock?
  func outputFormat(forBus: Int) -> AVAudioFormat { format }
  func setVoiceProcessingEnabled(_ on: Bool) throws { voice = on }
  func installTap(
    onBus: Int, bufferSize: AVAudioFrameCount, format: AVAudioFormat?,
    block: @escaping AVAudioNodeTapBlock
  ) { tap = block }
  func removeTap(onBus: Int) { tap = nil }
}

extension MicrophoneModule {
  func test(_ sound: AVAudioPCMBuffer, start: Double) async throws {
    let call = CallContext()
    func open(_ echo: Bool) async throws -> String {
      try await openMicrophone(context: call, args: .init(echoCancellation: echo))
    }
    func read(_ ms: Int64 = 0) async throws -> MicrophoneRead {
      try await readMicrophone(context: call, args: .init(overlapMs: ms))
    }
    let denied = try await open(false)
    precondition(denied == "denied")
    context.allowed = true
    let granted = try await open(false)
    let input = engine!.inputNode
    precondition(granted == "granted" && !input.voice)
    #if os(iOS)
      let session = AVAudioSession.sharedInstance()
      precondition(session.category == .playAndRecord && session.mode == .measurement)
      precondition(session.categoryOptions == [.defaultToSpeaker])
    #endif
    let block = AVAudioPCMBuffer(pcmFormat: input.format, frameCapacity: sound.frameLength)!
    block.frameLength = sound.frameLength
    for channel in 0..<2 {
      block.floatChannelData![channel].update(
        from: sound.floatChannelData![0], count: Int(sound.frameLength))
    }
    let tap = input.tap!
    func send(_ n: Int) {
      let host = AVAudioTime.hostTime(forSeconds: start / 1000 + Double(n) / 10)
      tap(block, AVAudioTime(hostTime: host, sampleTime: Int64(n * 4800), atRate: 48000))
    }
    send(0)
    let first = try await read()
    let click = first.samples.withUnsafeBytes {
      $0.loadUnaligned(fromByteOffset: 60 * 4, as: Float.self)
    }
    precondition(first.sampleRate == 48000 && click == 0.75)
    precondition(abs(first.clockMs! + 60 * 1000 / Double(first.sampleRate) - start - 1.25) < 0.001)
    send(1)
    let overlap = try await read(50)
    precondition(overlap.repeated == 2400 && overlap.samples.count == 7200 * 4)
    for n in 2...22 { send(n) }
    let late = try await read()
    precondition(late.missed == 4800 && late.samples.count == 96000 * 4)
    send(23)
    send(25)
    let before = try await read()
    precondition(before.missed == 0 && before.samples.count == 4800 * 4)
    precondition(abs(before.clockMs! - start - 2300) < 0.001)
    let gap = try await read(100)
    precondition(gap.repeated == 0 && gap.samples.count == 4800 * 4)
    precondition(abs(gap.clockMs! - start - 2500) < 0.001)
    let stereo = AVAudioFormat(
      commonFormat: .pcmFormatFloat32, sampleRate: 48000, channels: 2, interleaved: true)!
    let pair = AVAudioPCMBuffer(pcmFormat: stereo, frameCapacity: 2)!
    pair.frameLength = 2
    pair.floatChannelData![0].update(from: [1, 0, -1, 0.5], count: 4)
    tap(pair, AVAudioTime(hostTime: AVAudioTime.hostTime(forSeconds: start / 1000 + 2.6)))
    let mono = try await read()
    precondition(mono.samples == [Float(0.5), -0.25].withUnsafeBytes { Array($0) })
    for n in 0...21 { send(30 + 2 * n) }
    engine!.stop()
    for n in 2...21 {
      let segment = try await read(50)
      precondition(segment.missed == (n == 2 ? 9600 : 0))
      precondition(
        segment.state == "paused" && segment.repeated == 0 && segment.samples.count == 4800 * 4)
      precondition(abs(segment.clockMs! - start - Double(3000 + 200 * n)) < 0.001)
    }
    precondition(input.tap == nil)
    send(26)
    let resumed = try await read()
    precondition(resumed.state == "listening" && resumed.samples.isEmpty)
    func post(_ name: Notification.Name, _ info: [String: UInt] = [:], pauses: Bool = true)
      async throws
    {
      let old = engine!
      let callback = old.inputNode.tap!
      NotificationCenter.default.post(name: name, object: old, userInfo: info)
      await Task { @MainActor in }.value
      if !pauses {
        precondition(engine === old && old.isRunning)
        return
      }
      precondition(old.stopped && old.inputNode.tap == nil && engine == nil)
      #if os(iOS)
        session.checkRestored()
      #endif
      retry = .now
      let pending = try await read()
      precondition(pending.state == "paused" && engine != nil)
      callback(block, AVAudioTime(hostTime: 1))
      let current = try await read()
      precondition(current.state == "listening" && current.samples.isEmpty)
    }
    try await post(.AVAudioEngineConfigurationChange)
    #if os(iOS)
      try await post(
        AVAudioSession.interruptionNotification,
        [AVAudioSessionInterruptionTypeKey: AVAudioSession.InterruptionType.began.rawValue])
      try await post(
        AVAudioSession.interruptionNotification,
        [AVAudioSessionInterruptionTypeKey: AVAudioSession.InterruptionType.ended.rawValue],
        pauses: false)
      try await post(
        AVAudioSession.routeChangeNotification,
        [
          AVAudioSessionRouteChangeReasonKey: AVAudioSession.RouteChangeReason.categoryChange
            .rawValue
        ], pauses: false)
      try await post(
        AVAudioSession.routeChangeNotification,
        [
          AVAudioSessionRouteChangeReasonKey: AVAudioSession.RouteChangeReason.newDeviceAvailable
            .rawValue
        ])
      try await post(AVAudioSession.mediaServicesWereResetNotification)
      try await post(UIApplication.didEnterBackgroundNotification)
    #else
      try await post(NSApplication.didResignActiveNotification)
    #endif
    let voice = try await open(true)
    precondition(voice == "granted" && engine!.inputNode.voice)
    #if os(iOS)
      precondition(session.category == .playAndRecord && session.mode == .voiceChat)
      precondition(session.categoryOptions == [.defaultToSpeaker, .allowBluetoothHFP])
    #endif
    try await closeMicrophone(context: call, args: .init())
    #if os(iOS)
      session.checkRestored()
    #endif
    let closed = try await read()
    precondition(closed.state == "closed" && engine == nil)
  }
}

@MainActor final class AVAudioEngine {
  let inputNode = Input()
  var running = false
  nonisolated var isRunning: Bool { MainActor.assumeIsolated { running } }
  var stopped = false
  var player: AVAudioPlayerNode!
  let mainMixerNode: Void = ()
  func attach(_ node: AVAudioPlayerNode) { player = node }
  func connect(_ node: AVAudioPlayerNode, to: Void, format: AVAudioFormat) {
    precondition(format.sampleRate == 48000 && format.channelCount == 1)
  }
  func start() throws {
    running = true
  }
  func stop() {
    running = false
    stopped = true
  }
}

@MainActor final class AVAudioPlayerNode {
  var sampleTime: Int64 = 3000
  var sampleRate = 48000.0
  let outputPresentationLatency = 0.02
  var sound: AVAudioPCMBuffer!
  var playing = false
  var completed: (() -> Void)?
  /// The device clock read 100 s when frame `sampleTime` was rendered.
  var clock = AVAudioTime(hostTime: AVAudioTime.hostTime(forSeconds: 100))
  var lastRenderTime: AVAudioTime? { playing ? clock : nil }
  func playerTime(forNodeTime: AVAudioTime) -> AVAudioPlayerNode? { self }
  func scheduleBuffer(
    _ buffer: AVAudioPCMBuffer, completionCallbackType: AVAudioPlayerNodeCompletionCallbackType,
    completionHandler: @escaping (AVAudioPlayerNodeCompletionCallbackType) -> Void
  ) {
    sound = buffer
    completed = { completionHandler(.dataPlayedBack) }
    let frames = buffer.floatChannelData![0]
    precondition(buffer.frameLength == 4800 && completionCallbackType == .dataPlayedBack)
    precondition(frames[0] == 0 && frames[1] == 0.119027704)
    precondition(frames[59] == 0 && frames[60] == 0.75 && frames[61] == -0.75)
  }
  func play() { playing = completed != nil }
}

extension AudioModule {
  var engine: AVAudioEngine? { playing?.0 }
}

@main struct AudioTest {
  @MainActor static func main() async throws {
    let module = AudioModule()
    let context = CallContext()
    func start(
      _ at: Double = 1.25, sample: Int64 = 0, gain: Double = 0.5, gate: DispatchSemaphore? = nil
    ) async throws -> Double {
      let cues = [
        SoundCue(sample: sample, atMs: at, gain: gain), SoundCue(atMs: at, gain: 1),
        SoundCue(sample: 1, atMs: 1.0 / 96, gain: 0.2),
        SoundCue(sample: 1, atMs: 1.0 / 96, gain: 0.1),
      ]
      return try await module.scheduleSounds(context: context, args: .init(cues: cues, gate: gate))
    }
    func expect(_ take: Double, _ ms: Double, start: Double? = nil) async throws {
      let value = try await module.transportTime(context: context, args: .init())
      precondition(
        value.take == take && value.timeMs == ms, "Expected \(take) at \(ms), got \(value)")
      precondition(
        start == nil ? value.startClockMs == nil : abs(value.startClockMs! - start!) < 0.001,
        "Expected a start at \(String(describing: start)), got \(value)")
    }

    // Queue the second call on this actor, then hold the detached mix until that call returns.
    let gate = DispatchSemaphore(value: 0)
    let invalid = Task { @MainActor in
      defer { gate.signal() }
      return try? await start(99.999)
    }
    let take = try await start(gate: gate)
    let refused = await invalid.value
    precondition(refused == nil)
    let engine = module.engine!
    let badIndex = try? await start(sample: .max)
    let badTime = try? await start(.nan)
    let badGain = try? await start(gain: .nan)
    precondition(badIndex == nil && badTime == nil && badGain == nil)
    // The first frame left 62.5 ms before the last, and takes 20 ms to the output.
    engine.player.clock = AVAudioTime(sampleTime: 3000, atRate: 48000)
    try await expect(take, 62.5)
    engine.player.clock = AVAudioTime(hostTime: AVAudioTime.hostTime(forSeconds: 100))
    try await expect(take, 62.5, start: 99957.5)
    let position = try await module.transportTime(context: context, args: .init())
    let microphone = MicrophoneModule()
    try await microphone.test(engine.player.sound, start: position.startClockMs!)
    // Playback stalls for 200 ms.
    engine.player.clock = AVAudioTime(hostTime: AVAudioTime.hostTime(forSeconds: 100.2))
    try await expect(take, 62.5, start: 100157.5)
    engine.player.sampleRate = 0
    try await expect(take, 0, start: 100157.5)
    engine.player.sampleRate = 48000
    engine.stop()
    try await expect(0, 0)

    // A stop can trigger the callback or follow it before the main actor runs.
    for interrupted in [true, false] {
      let next = try await start()
      let current = module.engine!
      current.running = !interrupted
      current.player.completed!()
      current.running = false
      let deadline = ContinuousClock.now + .seconds(10)
      while !current.stopped && ContinuousClock.now < deadline { await Task.yield() }
      precondition(current.stopped)
      try await expect(
        interrupted ? 0 : next, interrupted ? 0 : 100, start: interrupted ? nil : 99957.5)
    }

    for destroy in [false, true] {
      _ = try await start()
      let engine = module.engine!
      let hold = DispatchSemaphore(value: 0)
      let stop = Task { @MainActor in
        defer { hold.signal() }
        if destroy {
          module.destroy()
        } else {
          try await module.stopTransport(context: context, args: .init())
        }
      }
      let cancelled = try? await start(gate: hold)
      try await stop.value
      precondition(cancelled == nil && module.engine == nil && !engine.isRunning)
      try await expect(0, 0)
    }
  }
}
