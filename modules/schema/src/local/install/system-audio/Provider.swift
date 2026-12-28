import AppKit
import AudioToolbox
import CoreAudio
import ExactAppModules
import ExactModules
import Foundation
import UniformTypeIdentifiers

struct Take: Sendable {
  let url: URL
  let teardown: OSStatus
}

protocol Recorder: Sendable {
  @available(macOS 14.2, *)
  func start(_ pid: pid_t) async throws
  func stop() async throws -> Take
  func destroy() async
}

final class SystemAudioModule: ExactModule {
  private enum State {
    case idle
    case starting(Task<Void, Error>)
    case recording, stopping, closed
  }
  private var state = State.idle
  var recorder: any Recorder = ProcessRecorder()
  private var pending: Take?
  private var panel: NSSavePanel?

  private func checkLive() throws {
    if case .closed = state { throw CancellationError() }
    try Task.checkCancellation()
  }

  func startProcessRecording(
    context: CallContext, args: LocalSystemAudio_StartProcessRecordingArgs
  ) async throws -> Bool {
    try checkLive()
    guard case .idle = state else { throw ModuleCallError.busy(resource: "process audio") }
    guard pending == nil else {
      throw refusal("Save or discard the last recording first.")
    }
    guard #available(macOS 14.2, *) else {
      throw refusal("Process recording needs macOS 14.2 or later.")
    }
    guard let pid = pid_t(exactly: args.pid), pid > 0, pid != getpid() else {
      throw refusal("Choose the PID of another process playing audio.")
    }
    let setup = Task { [recorder] in try await recorder.start(pid) }
    state = .starting(setup)
    let result = await withTaskCancellationHandler {
      await setup.result
    } onCancel: {
      setup.cancel()
    }
    guard case .starting(let current) = state, current == setup else { throw CancellationError() }
    state = .idle
    try result.get()
    state = .recording
    if Task.isCancelled {
      state = .stopping
      await recorder.destroy()
      if case .stopping = state { state = .idle }
      throw CancellationError()
    }
    return true
  }

  func stopProcessRecording(
    context call: CallContext, args: LocalSystemAudio_StopProcessRecordingArgs
  ) async throws -> Bool {
    try checkLive()
    let setup: Task<Void, Error>?
    switch state {
    case .starting(let task): setup = task
    case .recording: setup = nil
    case .idle where pending != nil: setup = nil
    case .idle: throw refusal("Start a process recording first.")
    default: throw ModuleCallError.busy(resource: "process audio")
    }
    state = .stopping
    defer {
      if case .closed = state { discard() } else { state = .idle }
    }
    try await setup?.value
    if pending == nil { pending = try await recorder.stop() }
    try checkLive()
    guard let take = pending else { throw CancellationError() }
    let destination = try await chooseDestination(call)
    try checkLive()
    guard let destination else { return false }
    try await Task.detached {
      try Data(contentsOf: take.url, options: .alwaysMapped).write(
        to: destination, options: .atomic)
    }.value
    discard()
    try checkLive()
    if take.teardown != noErr {
      throw refusal("Recording saved. Core Audio reported error \(take.teardown) during cleanup.")
    }
    return true
  }

  private func chooseDestination(_ call: CallContext) async throws -> URL? {
    defer { panel = nil }
    return try await context.present(call) { window, reply in
      let panel = NSSavePanel()
      self.panel = panel
      panel.nameFieldStringValue = "Recording.caf"
      panel.allowedContentTypes = [.init(filenameExtension: "caf")!]
      panel.beginSheetModal(for: window) { answer in
        _ = reply.send(answer == .OK ? panel.url : nil)
      }
      return { panel.cancel(nil) }
    }
  }

  func discardProcessRecording(
    context: CallContext, args: LocalSystemAudio_DiscardProcessRecordingArgs
  ) async throws -> Bool {
    try checkLive()
    guard case .idle = state else { throw ModuleCallError.busy(resource: "process audio") }
    guard pending != nil else { return false }
    discard()
    return true
  }

  private func discard() {
    if let pending { try? FileManager.default.removeItem(at: pending.url) }
    pending = nil
  }

  override func destroy() {
    let previous = state
    state = .closed
    switch previous {
    case .idle: discard()
    case .starting(let setup):
      setup.cancel()
      Task { [recorder] in
        _ = await setup.result
        await recorder.destroy()
      }
    case .recording: Task { [recorder] in await recorder.destroy() }
    case .stopping: panel?.cancel(nil)
    case .closed: break
    }
  }
}

private func refusal(_ reason: String) -> ModuleCallError {
  .declaredRefusal(reason: reason)
}

private func check(_ status: OSStatus, _ operation: String) throws {
  guard status == noErr else {
    throw refusal("Could not \(operation) (Core Audio \(status)).")
  }
}

// Serialize setup and teardown off the main actor, including a stop during a permission prompt.
private actor ProcessRecorder: Recorder {
  private var tap = AudioObjectID(kAudioObjectUnknown)
  private var device = AudioObjectID(kAudioObjectUnknown)
  private var callback: AudioDeviceIOProcID?
  private var output: RecordingFile?

  @available(macOS 14.2, *)
  static func source(_ process: AudioObjectID) -> CATapDescription {
    let description = CATapDescription(stereoMixdownOfProcesses: [process])
    description.isPrivate = true
    description.name = "Process recording"
    if #available(macOS 26, *) { description.isProcessRestoreEnabled = false }
    return description
  }

  @available(macOS 14.2, *)
  func start(_ pid: pid_t) throws {
    guard output == nil else { throw ModuleCallError.busy(resource: "process audio") }
    try Task.checkCancellation()
    var address = AudioObjectPropertyAddress(
      mSelector: kAudioHardwarePropertyTranslatePIDToProcessObject,
      mScope: kAudioObjectPropertyScopeGlobal, mElement: kAudioObjectPropertyElementMain)
    var process = AudioObjectID(kAudioObjectUnknown)
    var size = UInt32(MemoryLayout.size(ofValue: process))
    var selected = pid
    guard
      AudioObjectGetPropertyData(
        AudioObjectID(kAudioObjectSystemObject), &address, UInt32(MemoryLayout<pid_t>.size),
        &selected, &size, &process) == noErr, process != kAudioObjectUnknown
    else { throw refusal("Choose a running process that has opened audio.") }

    let description = Self.source(process)
    do {
      try check(AudioHardwareCreateProcessTap(description, &tap), "tap the selected process")
      let settings: [String: Any] = [
        kAudioAggregateDeviceNameKey: description.name,
        kAudioAggregateDeviceUIDKey: UUID().uuidString,
        kAudioAggregateDeviceIsPrivateKey: true,
        kAudioAggregateDeviceTapAutoStartKey: true,
        kAudioAggregateDeviceTapListKey: [[kAudioSubTapUIDKey: description.uuid.uuidString]],
      ]
      try check(
        AudioHardwareCreateAggregateDevice(settings as CFDictionary, &device),
        "create a private recording device")
      var format = AudioStreamBasicDescription()
      size = UInt32(MemoryLayout.size(ofValue: format))
      address.mSelector = kAudioTapPropertyFormat
      try check(
        AudioObjectGetPropertyData(tap, &address, 0, nil, &size, &format),
        "read the tap format")
      let file = try RecordingFile(format)
      output = file
      try check(
        AudioDeviceCreateIOProcIDWithBlock(&callback, device, nil) {
          @Sendable _, input, _, _, _ in file.append(input)
        }, "connect the recorder")
      try check(
        AudioDeviceStart(device, callback), "start capture. Check System Audio Recording access")
      try Task.checkCancellation()
    } catch {
      _ = disconnect()
      throw error
    }
  }

  func stop() throws -> Take {
    guard let file = output else { throw refusal("Start a process recording first.") }
    return try file.finish(teardown: disconnect())
  }

  func destroy() {
    _ = disconnect()
  }

  private func disconnect() -> OSStatus {
    var status = noErr
    if let callback {
      status = AudioDeviceStop(device, callback)
      let result = AudioDeviceDestroyIOProcID(device, callback)
      if status == noErr { status = result }
      self.callback = nil
    }
    if device != kAudioObjectUnknown {
      let result = AudioHardwareDestroyAggregateDevice(device)
      if status == noErr { status = result }
      device = AudioObjectID(kAudioObjectUnknown)
    }
    if #available(macOS 14.2, *), tap != kAudioObjectUnknown {
      let result = AudioHardwareDestroyProcessTap(tap)
      if status == noErr { status = result }
      tap = AudioObjectID(kAudioObjectUnknown)
    }
    output = nil
    return status
  }
}

// A failed disconnect can leave callbacks in flight. Never block the audio thread.
private final class RecordingFile: @unchecked Sendable {
  let url = FileManager.default.temporaryDirectory.appendingPathComponent(
    UUID().uuidString + ".caf")
  private let lock = NSLock()
  private let stride: UInt32
  private var file: ExtAudioFileRef?
  private var status = noErr
  private var received = false
  private var saved = false

  init(_ format: AudioStreamBasicDescription) throws {
    guard format.mFormatID == kAudioFormatLinearPCM, format.mBytesPerFrame > 0 else {
      throw refusal("The tap did not supply PCM audio.")
    }
    stride = format.mBytesPerFrame
    var disk = format
    if disk.mFormatFlags & kAudioFormatFlagIsNonInterleaved != 0 {
      disk.mFormatFlags &= ~kAudioFormatFlagIsNonInterleaved
      disk.mBytesPerPacket *= disk.mChannelsPerFrame
      disk.mBytesPerFrame *= disk.mChannelsPerFrame
    }
    try check(
      ExtAudioFileCreateWithURL(url as CFURL, kAudioFileCAFType, &disk, nil, 0, &file),
      "create a recording")
    var client = format
    try check(
      ExtAudioFileSetProperty(
        file!, kExtAudioFileProperty_ClientDataFormat,
        UInt32(MemoryLayout.size(ofValue: format)), &client), "set the tap format")
    try check(ExtAudioFileWriteAsync(file!, 0, nil), "prepare the recording buffer")
  }

  func append(_ buffers: UnsafePointer<AudioBufferList>) {
    guard lock.try() else { return }
    defer { lock.unlock() }
    guard let file else { return }
    let list = UnsafeMutableAudioBufferListPointer(UnsafeMutablePointer(mutating: buffers))
    guard !list.isEmpty else { return }
    var frames = UInt32.max
    for buffer in list {
      guard buffer.mData != nil else { return }
      frames = min(frames, buffer.mDataByteSize / stride)
    }
    guard status == noErr, frames > 0 else { return }
    received = true
    status = ExtAudioFileWriteAsync(file, frames, buffers)
  }

  func finish(teardown: OSStatus) throws -> Take {
    lock.lock()
    defer { lock.unlock() }
    try check(status, "write the recording")
    guard received else {
      throw refusal("No audio buffers arrived. Check the process and capture permission.")
    }
    let result = ExtAudioFileDispose(file!)
    file = nil
    try check(result, "finish the recording")
    saved = true
    return Take(url: url, teardown: teardown)
  }

  deinit {
    if let file { ExtAudioFileDispose(file) }
    if !saved { try? FileManager.default.removeItem(at: url) }
  }
}
