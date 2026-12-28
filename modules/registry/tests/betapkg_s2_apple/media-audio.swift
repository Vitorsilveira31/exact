import AVFoundation
import ExactModules
import Foundation

/// Counts activations; refuses them while `fail` is set.
final class Activation: ExactMediaAudioSessionActivation, @unchecked Sendable {
  let lock = NSLock()
  var activations = 0
  var deactivations = 0
  var fail = false

  func activate() throws {
    try lock.withLock {
      if fail { throw CocoaError(.featureUnsupported) }
      activations += 1
    }
  }

  func deactivate() { lock.withLock { deactivations += 1 } }

  var counts: (Int, Int) { lock.withLock { (activations, deactivations) } }
}

/// Holds `activate()` open: signals `entered`, then waits for `proceed`.
final class HeldActivation: ExactMediaAudioSessionActivation, @unchecked Sendable {
  let entered = DispatchSemaphore(value: 0)
  let proceed = DispatchSemaphore(value: 0)
  let lock = NSLock()
  var deactivations = 0

  func activate() throws {
    entered.signal()
    proceed.wait()
  }

  func deactivate() { lock.withLock { deactivations += 1 } }
}

func waitOff(_ semaphore: DispatchSemaphore) async {
  await withCheckedContinuation { (done: CheckedContinuation<Void, Never>) in
    DispatchQueue.global().async {
      semaphore.wait()
      done.resume()
    }
  }
}

func code(_ error: Error?) -> String? {
  if case .custom(let code, _) = error as? ModuleCallError { return code }
  return nil
}

final class Holder {}

func files(_ dir: URL) -> [String] {
  (try? FileManager.default.contentsOfDirectory(atPath: dir.path)) ?? []
}

/// One second of silence written with the recorder's settings by the platform's MPEG-4 audio
/// file writer.
func writeRecorderFile(_ url: URL) throws {
  let file = try AVAudioFile(forWriting: url, settings: ExactMediaSession.recorderSettings())
  let format = file.processingFormat
  let buffer = AVAudioPCMBuffer(pcmFormat: format, frameCapacity: 48_000)!
  buffer.frameLength = 48_000
  try file.write(from: buffer)
}

@main
struct Probe {
  static func main() async {
    let checks = Checks()
    let root = FileManager.default.temporaryDirectory.appendingPathComponent(
      "media-audio-\(UUID().uuidString)")
    try? FileManager.default.createDirectory(at: root, withIntermediateDirectories: true)

    // Two sessions given one coordinator: releasing one hold leaves the other's.
    let activation = Activation()
    let shared = ExactMediaAudioSessions(activation: activation)
    let a = Holder()
    let b = Holder()
    let audio = AVAudioSession.sharedInstance()
    do {
      try audio.setCategory(.ambient)
      let recorder = ExactMediaAudioSessions.process
      try recorder.acquire(holder: ObjectIdentifier(a))
      do {
        _ = try ExactAudioHold(.voicePrompt)
        checks.that(false, "prompt replaced recording")
      } catch ModuleCallError.busy {
        checks.that(audio.category == .playAndRecord, "busy prompt changed recording")
      }
      recorder.release(holder: ObjectIdentifier(a))
      checks.that(audio.category == .ambient, "recording left autoplay above ambient")

      let first = try ExactAudioHold(.voicePrompt)
      let second = try ExactAudioHold(.voicePrompt)
      first.end()
      first.end()
      checks.that(
        audio.category == .playback && audio.mode == .voicePrompt
          && audio.categoryOptions.contains([.duckOthers, .interruptSpokenAudioAndMixWithOthers]),
        "late cancellation silenced the next prompt")
      do {
        try recorder.acquire(holder: ObjectIdentifier(b))
        recorder.release(holder: ObjectIdentifier(b))
        checks.that(false, "recording replaced a prompt")
      } catch ModuleCallError.busy {
        checks.that(recorder.holderCount == 0, "busy recording kept a hold")
      }

      let control = ControlAudio()
      control.end.withLock { $0 = {} }
      do {
        try control.activate()
        checks.that(false, "control replaced a prompt")
      } catch ModuleCallError.busy {
        checks.that(audio.mode == .voicePrompt, "busy control changed the prompt")
      }
      second.end()
      checks.that(audio.category == .ambient, "last prompt left autoplay above ambient")

      try control.activate()
      checks.that(
        audio.category == .playAndRecord && audio.categoryOptions.contains(.mixWithOthers),
        "control lost its mixing policy")
      let peer = try ExactAudioHold(.controlRecording)
      control.deactivate()
      checks.that(audio.category == .playAndRecord, "control ended another recording")
      peer.end()
      checks.that(audio.category == .ambient, "control left recording active")

      let system = ExactMediaSystemAudioSession()
      try system.activate()
      try system.activate()
      do {
        try system.activate(.controlRecording)
        checks.that(false, "second activation accepted a different policy")
      } catch ModuleCallError.busy {
        checks.that(
          audio.categoryOptions.contains(.defaultToSpeaker), "second activation changed route")
      }
      system.deactivate()

      let prompt = try ExactAudioHold(.voicePrompt)
      try audio.setCategory(.soloAmbient, mode: .default)
      prompt.end()
      checks.that(audio.category == .soloAmbient, "release overwrote an external category")

      // The probe refuses activation from soloAmbient after the new settings are applied.
      do {
        _ = try ExactAudioHold(.voicePrompt)
        checks.that(false, "activation did not fail")
      } catch CocoaError.featureUnsupported {
        checks.that(
          audio.category == .soloAmbient && audio.mode == .default && audio.categoryOptions.isEmpty,
          "failed activation lost prior settings")
      }
      try audio.setCategory(.ambient)
      _ = try ExactAudioHold(.voicePrompt)
      checks.that(audio.category == .ambient, "dropped prompt did not restore ambient")

      try audio.setCategory(.playback, mode: .moviePlayback, options: .mixWithOthers)
      let autoplay = try ExactAudioHold(.ambient)
      checks.that(audio.category == .ambient, "autoplay ignored silent mode")
      autoplay.end()
      checks.that(
        audio.category == .playback && audio.mode == .moviePlayback
          && audio.categoryOptions == .mixWithOthers,
        "autoplay lost prior settings")
      try audio.setCategory(.ambient)
    } catch {
      checks.that(false, "audio policy failed \(error)")
    }

    try? shared.acquire(holder: ObjectIdentifier(a))
    try? shared.acquire(holder: ObjectIdentifier(b))
    checks.that(activation.counts == (1, 0), "a second holder activated the audio session again")
    shared.release(holder: ObjectIdentifier(b))
    checks.that(
      activation.counts.1 == 0 && shared.holderCount == 1,
      "releasing one holder deactivated the audio session another still holds")
    shared.release(holder: ObjectIdentifier(b))
    checks.that(shared.holderCount == 1, "a second release of one holder dropped another's hold")
    shared.release(holder: ObjectIdentifier(a))
    checks.that(activation.counts == (1, 1), "the last release did not deactivate")

    // A refused activation leaves the process audio session alone.
    let failing = Activation()
    failing.fail = true
    let failingSessions = ExactMediaAudioSessions(activation: failing)
    let dir = root.appendingPathComponent("rollback")
    try? FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true)
    let session = ExactMediaSession(audioSessions: failingSessions, tempDirectory: dir)
    var first: Error?
    do {
      try await session.startAudioRecording(
        context: context(), args: ExactMedia_StartAudioRecordingArgs())
    } catch { first = error }
    checks.that(
      first is CocoaError,
      "a refused activation did not fail the start: \(String(describing: first))")
    checks.that(failing.counts == (0, 0), "a failed activation deactivated the audio session")
    checks.that(failingSessions.holderCount == 0, "a failed start kept its audio session hold")
    checks.that(files(dir).isEmpty, "a failed start left a file: \(files(dir))")
    var second: Error?
    do {
      try await session.startAudioRecording(
        context: context(), args: ExactMedia_StartAudioRecordingArgs())
    } catch { second = error }
    checks.that(
      second is CocoaError,
      "a failed start left the session recording: \(String(describing: second))")
    var stop: Error?
    do {
      _ = try await session.stopAudioRecording(
        context: context(), args: ExactMedia_StopAudioRecordingArgs())
    } catch { stop = error }
    checks.that(
      stop as? ModuleCallError
        == .custom(code: "NotRecording", message: "no active recording in session"),
      "a stop after a failed start found a recording")

    // The platform recorder: a spawned process has no microphone grant, so it refuses to
    // start, and the start rolls back its hold and its file.
    let platform = Activation()
    let platformSessions = ExactMediaAudioSessions(activation: platform)
    let recDir = root.appendingPathComponent("record")
    try? FileManager.default.createDirectory(at: recDir, withIntermediateDirectories: true)
    let recording = ExactMediaSession(audioSessions: platformSessions, tempDirectory: recDir)
    do {
      try await recording.startAudioRecording(
        context: context(), args: ExactMedia_StartAudioRecordingArgs())
      _ = try await recording.stopAudioRecording(
        context: context(), args: ExactMedia_StopAudioRecordingArgs())
    } catch {}
    checks.that(
      platformSessions.holderCount == 0 && platform.counts == (1, 1),
      "the recorder did not release its successful activation before destroy")
    await recording.destroy(sessionId: 1)
    checks.that(files(recDir).isEmpty, "destroy left a recording file: \(files(recDir))")

    // A destroyed session refuses to start.
    var afterDestroy: Error?
    do {
      try await recording.startAudioRecording(
        context: context(), args: ExactMedia_StartAudioRecordingArgs())
    } catch { afterDestroy = error }
    checks.that(
      afterDestroy as? ModuleCallError
        == .custom(code: "SESSION_DESTROYED", message: "@exact/media session is destroyed"),
      "a start after teardown did not report SESSION_DESTROYED")

    // A `destroy()` while activation is held open ends the start before the recorder exists
    // (a spawned process has no microphone grant, so a recorder would refuse to start) and
    // gives back the hold.
    let held = HeldActivation()
    let heldSessions = ExactMediaAudioSessions(activation: held)
    let raceDir = root.appendingPathComponent("race")
    try? FileManager.default.createDirectory(at: raceDir, withIntermediateDirectories: true)
    let racing = ExactMediaSession(audioSessions: heldSessions, tempDirectory: raceDir)
    let start = Task { () -> Error? in
      do {
        try await racing.startAudioRecording(
          context: context(), args: ExactMedia_StartAudioRecordingArgs())
        return nil
      } catch { return error }
    }
    await waitOff(held.entered)
    await racing.destroy(sessionId: 1)
    held.proceed.signal()
    let raced = await start.value
    checks.that(
      code(raced) == "SESSION_DESTROYED",
      "a start destroy() overtook during activation reached the recorder: \(String(describing: raced))"
    )
    checks.that(
      heldSessions.holderCount == 0 && held.lock.withLock({ held.deactivations }) == 1,
      "a start destroy() overtook kept its audio session hold")
    checks.that(files(raceDir).isEmpty, "a start destroy() overtook left a file: \(files(raceDir))")

    // The production construction: sessions made without a coordinator share the process's.
    let plain = ExactMediaSession()
    let placed = ExactMediaSession(tempDirectory: root)
    checks.that(
      plain.audioSessions === ExactMediaAudioSessions.process
        && placed.audioSessions === ExactMediaAudioSessions.process,
      "a session made without a coordinator does not share the process's")
    await plain.destroy(sessionId: 1)
    await placed.destroy(sessionId: 1)

    // The output's length is bounded, and its framing is read from the file the platform
    // writes with the recorder's settings: one `moov`, no `moof`.
    let bounded = ExactMediaSession.recordedOutput(
      durationMs: Double(ExactMediaSession.maxRecordingDurationMs + 5_000),
      file: nil)
    checks.that(
      bounded.durationMs == ExactMediaSession.maxRecordingDurationMs,
      "a recording longer than the bound reported \(bounded.durationMs) ms")
    let m4a = root.appendingPathComponent("recorder.m4a")
    var wrote = true
    do { try writeRecorderFile(m4a) } catch { wrote = false }
    checks.that(wrote, "the recorder's settings could not write an MPEG-4 audio file")
    let boxes = ExactMediaSession.topLevelBoxes(of: m4a)
    checks.that(
      boxes.first == "ftyp" && boxes.filter { $0 == "moov" }.count == 1 && !boxes.contains("moof"),
      "the recorder's file has unexpected top-level boxes \(boxes)")
    let output = ExactMediaSession.recordedOutput(durationMs: 1000, file: m4a)
    checks.that(!output.fragmentedMp4, "an MPEG-4 recording claimed fragmented MP4 framing")
    // A file with movie fragments reads as fragmented.
    let fragmentedUrl = root.appendingPathComponent("fragmented.mp4")
    var fragmented = Data()
    for type in ["ftyp", "moov", "moof", "mdat"] {
      fragmented.append(contentsOf: [0, 0, 0, 8])
      fragmented.append(contentsOf: Array(type.utf8))
    }
    try? fragmented.write(to: fragmentedUrl)
    checks.that(
      ExactMediaSession.recordedOutput(durationMs: 0, file: fragmentedUrl)
        .fragmentedMp4,
      "a file with movie fragments did not read as fragmented")

    try? FileManager.default.removeItem(at: root)
    checks.finish()
  }
}
